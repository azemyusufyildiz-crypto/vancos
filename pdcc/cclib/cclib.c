/* Released to the public domain.
 *
 * Anyone and anything may copy, edit, publish,
 * use, compile, sell and distribute this work
 * and all its parts in any form for any purpose,
 * commercial and non-commercial, without any restrictions,
 * without complying with any conditions
 * and by any means.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include "cclib.h"
#include "diag.h"
#include "lexer.h"
#include "support.h"
#include "xmalloc.h"

void cc_codegen (cc_reader *reader, const cc_expr *expr);

/* Some memory needs to be allocated until the end of program
 * and then all of it can be freed together instead of individually.
 */
#define pxmalloc xmalloc

typedef struct cc_id_decl {
    struct cc_id_decl *prev;
    const char *name;
    cc_tree decl;
} cc_id_decl;

typedef struct cc_scope {
    struct cc_scope *outer;
    struct cc_id_decl *id_decl;
} cc_scope;

static cc_tree entering_function;
static cc_scope *cur_scope;

static void add_to_scope (const char *name, cc_tree decl)
{
    cc_id_decl *id_decl = xmalloc (sizeof *id_decl);

    id_decl->prev = cur_scope->id_decl;
    cur_scope->id_decl = id_decl;
    id_decl->name = name;
    id_decl->decl = decl;
}

static void enter_scope (void)
{
    cc_scope *scope = xmalloc (sizeof *scope);

    scope->outer = cur_scope;
    cur_scope = scope;
    scope->id_decl = NULL;

    if (entering_function) {
        size_t i;
        cc_expr *fn = (void *)entering_function;

        for (i = 0; i < fn->data.decl.var->type.data.f.n_params; i++) {
            add_to_scope (fn->data.decl.var->type.data.f.params[i].name,
                          &fn->data.decl.var->type.data.f.params[i]);
        }

        entering_function = NULL;
    }
}

static void exit_scope (void)
{
    cc_id_decl *id_decl;
    cc_scope *scope = cur_scope;

    cur_scope = cur_scope->outer;
    for (id_decl = scope->id_decl; id_decl; id_decl = scope->id_decl) {
        scope->id_decl = id_decl->prev;
        free (id_decl);
    }
    free (scope);
}

static void search_scope (cc_token *tok)
{
    cc_scope *scope;
    cc_id_decl *id_decl;

    tok->id_kind = CC_ID_ID;

    for (scope = cur_scope; scope; scope = scope->outer) {
        for (id_decl = scope->id_decl; id_decl; id_decl = id_decl->prev) {
            if (!strcmp (tok->data.name, id_decl->name)) {
                tok->decl = id_decl->decl;
                if (TREE_TYPE (tok->decl) == CC_TREE_TYPE) {
                    tok->id_kind = CC_ID_TYPE;
                }
                return;
            }
        }
    }
}

#define cc_parse_expression ccpexp

/** Stores all the scoped blocks for lookup of symbols */
static cc_expr *g_scoped_blocks = NULL;
static size_t g_n_scoped_blocks = 0;
static void cc_add_scoped_block(cc_expr block)
{
    g_scoped_blocks = xrealloc(g_scoped_blocks, (g_n_scoped_blocks + 1)
                               * sizeof(cc_expr));
    g_scoped_blocks[g_n_scoped_blocks++] = block;
}

static cc_expr *cc_get_scoped_block(size_t id)
{
    size_t i;
    for (i = 0; i < g_n_scoped_blocks; i++)
        if (g_scoped_blocks[i].id == id)
            return &g_scoped_blocks[i];
    return NULL;
}

static void cc_dump_type(cc_reader *reader, const cc_type *type);
static void cc_dump_variable(cc_reader *reader, const cc_variable *var);
static void cc_dump_expr(cc_reader *reader, const cc_expr *expr);
static void cc_resolve_symbol(cc_reader *reader, cc_token *tok);
static cc_expr cc_parse_assignment_expr (cc_reader *reader);
cc_expr cc_parse_expression (cc_reader *reader);
static cc_expr cc_parse_compound_statement (cc_reader *reader);
static cc_expr cc_parse_declaration_or_fndef (cc_reader *reader, int fndef_allowed);
static cc_expr cc_parse_cast_expr(cc_reader *reader);
static cc_expr cc_parse_conditional_expr(cc_reader *reader);
static void cc_parse_typedef_declarator(cc_reader *reader, cc_type *base_type, char **name, cc_type *final_type);

static void cc_dump_member(cc_reader *reader, const cc_member *member)
{
    cc_dump_type(reader, &member->type);
    printf("%s;\n", member->name);
}

static void cc_dump_type(cc_reader *reader, const cc_type *type)
{
    size_t i;
    for (i = 0; i < type->ptr_depth; i++)
    {
        if (type->ptr[i].flags & CC_PTRINFO_CONST)
            printf("const ");
        if (type->ptr[i].flags & CC_PTRINFO_VOLATILE)
            printf("volatile ");
        printf("*");
    }
    
    switch (type->mode)
    {
    case CC_TYPE_STRUCT:
        printf("struct %s {\n", type->name ? type->name : "<anonymous>");
        for (i = 0; i < type->data.s_or_u.n_members; i++)
            cc_dump_member(reader, &type->data.s_or_u.members[i]);
        printf("} ");
        break;
    case CC_TYPE_CHAR:
        printf("char ");
        break;
    case CC_TYPE_INT:
        printf("int ");
        break;
    case CC_TYPE_FLOAT:
        printf("float ");
        break;
    case CC_TYPE_LDOUBLE:
        printf("long double ");
        break;
    case CC_TYPE_LLONG:
        printf("long long ");
        break;
    case CC_TYPE_FUNCTION:
        cc_dump_type(reader, type->data.f.return_type);
        printf("<%s> ", type->name == NULL ? "anonymous" : type->name);
        break;
    default:
        printf("Unknown mode %x for type\n", type->mode);
        abort();
    }
}

static void cc_dump_variable(cc_reader *reader, const cc_variable *var)
{
    switch (var->linkage)
    {
    case CC_LINKAGE_AUTO:
        printf("auto ");
        break;
    case CC_LINKAGE_EXTERN:
        printf("extern ");
        break;
    case CC_LINKAGE_INLINE:
        printf("inline ");
        break;
    case CC_LINKAGE_THREAD_LOCAL:
        printf("thread_local ");
        break;
    case CC_LINKAGE_STATIC:
        printf("static ");
        break;
    case CC_LINKAGE_COROUTINE:
        printf("coroutine ");
        break;
    default:
        printf("Unknown linkage %x\n", var->linkage);
        abort();
    }
    cc_dump_type(reader, &var->type);
    if (var->type.mode == CC_TYPE_FUNCTION)
    {
        size_t i;
        printf("%s (", var->name);
        for (i = 0; i < var->type.data.f.n_params; i++)
        {
            const cc_param *param = &var->type.data.f.params[i];
            cc_dump_type(reader, &param->type);
            printf("%s, ", param->name);
        }

        if (var->type.data.f.variadic)
            printf("...");
        printf(")");

        if (var->block_expr)
        {
            printf("(Block of %s)::", var->name);
            cc_dump_expr(reader, var->block_expr);
        }
    }
    printf("\n");
}

static void cc_dump_expr(cc_reader *reader, const cc_expr *expr)
{
    size_t i;
    switch (expr->type)
    {
    case CC_EXPR_NONE:
        printf("/* none */");
        break;
    case CC_EXPR_CAST:
        printf("cast(");
        cc_dump_type(reader, &expr->data.cast.type);
        printf(")");
        break;
    case CC_EXPR_DECL:
        printf("declare(");
        cc_dump_variable(reader, expr->data.decl.var);
        printf(")");
        break;
    case CC_EXPR_VARREF:
        printf("var_ref(");
        cc_dump_variable(reader, expr->data.var_ref.var);
        printf(")");
        break;
    case CC_EXPR_IF:
        printf("if (");
        cc_dump_expr(reader, expr->data.if_else.cond_expr);
        printf(") \n");
        cc_dump_expr(reader, expr->data.if_else.body_expr);
        break;
    case CC_EXPR_RETURN:
        printf("return ");
        cc_dump_expr(reader, expr->data.ret.ret_expr);
        break;
    case CC_EXPR_CALL:
        printf("call ");
        if (expr->data.call.callee_func)
            cc_dump_variable(reader, expr->data.call.callee_func);
        else if (expr->data.call.callee)
            cc_dump_expr(reader, expr->data.call.callee);
        else
        {
            printf("No function on call expression???");
            abort();
        }

        printf(" (");
        for (i = 0; i < expr->data.call.n_params; i++)
        {
            const cc_expr *param_expr = &expr->data.call.params[i];
            cc_dump_expr(reader, param_expr);
        }
        printf(")");
        break;
    case CC_EXPR_STRING:
        printf("{");
        for (i = 0; i < strlen(expr->data.string.data); i++)
            printf("%u, ", expr->data.string.data[i]);
        printf("}");
        break;
    case CC_EXPR_CONSTANT:
        printf("(%lu)", expr->data._const.numval);
        break;
    case CC_EXPR_BLOCK:
        printf("(Start-Block) {\n");

        printf("types=%u\n", expr->data.block.n_types);
        for (i = 0; i < expr->data.block.n_types; i++)
            cc_dump_type(reader, expr->data.block.types[i]);

        printf("vars=%u\n", expr->data.block.n_vars);
        for (i = 0; i < expr->data.block.n_vars; i++)
            cc_dump_variable(reader, expr->data.block.vars[i]);

        for (i = 0; i < expr->data.block.n_exprs; i++)
            cc_dump_expr(reader, &expr->data.block.exprs[i]);
        printf("} (End-Block)\n");
        break;
    case CC_EXPR_ADDRESSOF:
        printf("addressof(");
        cc_dump_expr(reader, expr->data.addr_of.operand);
        printf(")");
        break;
    case CC_EXPR_TERNARY:
        printf("ternary(");
        cc_dump_expr(reader, expr->data.ternary.cond_expr);
        printf(", ");
        cc_dump_expr(reader, expr->data.ternary.true_expr);
        printf(", ");
        cc_dump_expr(reader, expr->data.ternary.false_expr);
        printf(")");
        break;
    case CC_EXPR_SIZEOF:
        printf("sizeof(");
        if (expr->data.sizeof_expr.type) {
            cc_dump_type(reader, expr->data.sizeof_expr.type);
        } else {
            cc_dump_expr(reader, expr->data.sizeof_expr.expr);
        }
        printf(")");
        break;
    case CC_EXPR_ASSIGN_OP:
        printf("assign_op(");
        cc_dump_expr(reader, expr->data.assign_op.left);
        printf(", %u, ", expr->data.assign_op.oper);
        cc_dump_expr(reader, expr->data.assign_op.right);
        printf(")");
        break;
    case CC_EXPR_BREAK:
        printf("break(%s)", expr->data.break_label);
        break;
    default:
        printf("Unknown EXPR type %u\n", expr->type);
        break;
    }
}

static size_t cc_eval_const_expr(cc_reader *reader, const cc_expr *expr)
{
    size_t left_val, right_val;
    if (expr == NULL) {
        cc_report(reader, CC_DL_ERROR, "Null expression in constant evaluation");
        return 0;
    }
    switch (expr->type) {
    case CC_EXPR_CONSTANT:
        return (size_t)expr->data._const.numval;
    case CC_EXPR_PLUS:
        left_val = cc_eval_const_expr(reader, expr->data.binary_op.left);
        right_val = cc_eval_const_expr(reader, expr->data.binary_op.right);
        return left_val + right_val;
    case CC_EXPR_MINUS:
        left_val = cc_eval_const_expr(reader, expr->data.binary_op.left);
        right_val = cc_eval_const_expr(reader, expr->data.binary_op.right);
        return left_val - right_val;
    case CC_EXPR_MUL:
        left_val = cc_eval_const_expr(reader, expr->data.binary_op.left);
        right_val = cc_eval_const_expr(reader, expr->data.binary_op.right);
        return left_val * right_val;
    case CC_EXPR_DIV:
        left_val = cc_eval_const_expr(reader, expr->data.binary_op.left);
        right_val = cc_eval_const_expr(reader, expr->data.binary_op.right);
        if (right_val == 0) {
            cc_report(reader, CC_DL_ERROR, "Division by zero in constant expression");
            return 0;
        }
        return left_val / right_val;
    case CC_EXPR_REM:
        left_val = cc_eval_const_expr(reader, expr->data.binary_op.left);
        right_val = cc_eval_const_expr(reader, expr->data.binary_op.right);
        if (right_val == 0) {
            cc_report(reader, CC_DL_ERROR, "Modulo by zero in constant expression");
            return 0;
        }
        return left_val % right_val;
    default:
        cc_report(reader, CC_DL_ERROR, "Array size must be a constant expression");
        return 0;
    }
}

/**
 * @brief Parse an array size (for local declarations, not parameters).
 *        Expects a constant expression and returns its value, or 1 if
 *        the size is omitted (e.g.  int a[] = {1,2,3}; ).
 */
static size_t cc_parse_array_size(cc_reader *reader)
{
    cc_expr size_expr;
    cc_consume_token(reader);   /* eat '[' */

    if (reader->curr_token->type == CC_TOKEN_RBRACKET) {
        /* Empty brackets - size will be determined by the initialiser later,
         * for now return 1 so we get at least the element size. */
        cc_consume_token(reader);  /* ']' */
        return 1;
    }

    size_expr = cc_parse_expression(reader);
    if (reader->curr_token->type != CC_TOKEN_RBRACKET)
        cc_report(reader, CC_DL_ERROR, "Expected ']' after array size");
    cc_consume_token(reader);

    /* The expression must be a compile-time constant; we just take the value. */
    return cc_eval_const_expr(reader, &size_expr);
}

static void ignore_arrays (cc_reader *reader)
{
    while (reader->curr_token->type == CC_TOKEN_LBRACKET) {
        while (reader->curr_token->type != CC_TOKEN_RBRACKET) {
            cc_consume_token(reader);
        }
        cc_consume_token(reader);
    }
}

/**
 * @brief Adds a type to the current scope
 * 
 * @param reader Reader object
 * @return cc_type* Type allocated (not owned)
 */
static cc_type *cc_add_type(cc_reader *reader)
{
    reader->curr_block->data.block.types
        = xrealloc(reader->curr_block->data.block.types,
                    (reader->curr_block->data.block.n_types + 1)
                    * sizeof(*reader->curr_block->data.block.types));
    reader->curr_block->data.block.types[reader->curr_block->data.block.n_types] = pxmalloc (sizeof (cc_type));
    return reader->curr_block->data.block.types[reader->curr_block->data.block.n_types++];
}

/**
 * @brief Adds a variable to the current scope
 * 
 * @param reader Reader object
 * @return cc_variable* Variable allocated (not owned)
 */
static cc_variable *cc_add_variable(cc_reader *reader)
{
    reader->curr_block->data.block.vars
        = xrealloc(reader->curr_block->data.block.vars,
                    (reader->curr_block->data.block.n_vars + 1)
                    * sizeof(*reader->curr_block->data.block.vars));
    reader->curr_block->data.block.vars[reader->curr_block->data.block.n_vars] = pxmalloc (sizeof (cc_variable));
    return reader->curr_block->data.block.vars[reader->curr_block->data.block.n_vars++];
}

/**
 * @brief Parses an expression of the form:
 * <type> <name> [<array_expr>] [ : <bitfield_width> ]
 *
 * Now correctly records array dimensions for struct members and skips bitfield widths.
 */
cc_member cc_parse_member(cc_reader *reader)
{
    cc_member member = {0};
    size_t dim;
    cc_expr width_expr;
    
    member.type = cc_parse_type(reader);
    if (reader->curr_token->type != CC_TOKEN_IDENT)
        cc_report(reader, CC_DL_ERROR, "Expected identifier after type on "
                                       "member declaration");
    TOKEN_GETSTR(member.name, reader->curr_token->data.name);
    cc_consume_token(reader);

    /* parse array dimensions (e.g. char filler[32]) */
    if (reader->curr_token->type == CC_TOKEN_LBRACKET) {
        /* we treat the first dimension as the primary array size;
           subsequent brackets are multiplied in (crude multi-dim support) */
        dim = cc_parse_array_size(reader);
        member.type.array_size = dim;

        while (reader->curr_token->type == CC_TOKEN_LBRACKET) {
            dim = cc_parse_array_size(reader);
            member.type.array_size *= dim;
        }
    }

    /* parse bitfield (e.g. int field:4) - just skip the colon and the constant */
    if (reader->curr_token->type == CC_TOKEN_COLON) {
        cc_consume_token(reader);          /* skip ':' */
        /* parse the bitfield width as a constant expression and ignore it */
        width_expr = cc_parse_expression(reader);
        if (width_expr.type != CC_EXPR_CONSTANT)
            cc_report(reader, CC_DL_WARNING, "Bitfield width should be a constant");
        /* ignore the width – we treat the member as a normal type */
    }

    return member;
}

/**
 * @brief Parses const-volatile qualifiers, stops at first non-cv
 * 
 * @param reader Reader object
 * @param type Type to parse cv from
 */
static void cc_parse_cv(cc_reader *reader, cc_type *type)
{
    while (1)
    {
        if (reader->curr_token->type == CC_TOKEN_KW_CONST)
        {
            if ((type->ptr[type->ptr_depth].flags & CC_PTRINFO_CONST) != 0)
                cc_report(reader, CC_DL_WARNING, "Redundant qualifier");
            type->ptr[type->ptr_depth].flags |= CC_PTRINFO_CONST;
        }
        else if (reader->curr_token->type == CC_TOKEN_KW_VOLATILE)
        {
            if ((type->ptr[type->ptr_depth].flags & CC_PTRINFO_VOLATILE) != 0)
                cc_report(reader, CC_DL_WARNING, "Redundant qualifier");
            type->ptr[type->ptr_depth].flags |= CC_PTRINFO_VOLATILE;
        }
        else
            break;
        cc_consume_token(reader);
    }
}

/* cc_parse_declspecs() is interested in st_type and type is only temporary,
 * so this returns st_type.
 */
static cc_type *cc_parse_struct_member_decl (cc_reader *reader, cc_type *type)
{
    cc_type *st_type = cc_add_type(reader);
    *st_type = *type;
    assert(reader->curr_token->type == CC_TOKEN_LBRACE);
    cc_consume_token(reader); /* Skip opening brace */
    while (reader->curr_token->type != CC_TOKEN_RBRACE)
    {
        if (type->mode == CC_TYPE_ENUM) {
            cc_consume_token(reader);
            continue;
        }
        /* <member-decl> <,> <member-decl> <,> <...> <;> */
        do
        {
            cc_member *member;
            if (reader->curr_token->type == CC_TOKEN_SEMICOLON)
                break;
            /* Add members of struct recursively, don't forget to
             * reallocate properly! */
            st_type->data.s_or_u.members
                = xrealloc(st_type->data.s_or_u.members,
                        (st_type->data.s_or_u.n_members + 1)
                        * sizeof(cc_member));
            member = &st_type->data.s_or_u.members[
                        st_type->data.s_or_u.n_members++];
            *member = cc_parse_member(reader);
            if (reader->curr_token->type != CC_TOKEN_COMMA)
                break;
            if (reader->curr_token->type != CC_TOKEN_IDENT)
                cc_report(reader, CC_DL_ERROR, "Expected identifier or "
                    "semicolon after comma but got \"%s\" instead",
                    g_token_info[reader->curr_block->type].name);
        } while (reader->curr_token->type == CC_TOKEN_COMMA);
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
            cc_report(reader, CC_DL_ERROR, "Expected semicolon after member "
                "declaration but got \"%s\" instead",
                g_token_info[reader->curr_block->type].name);
        cc_consume_token(reader);
    }
    if (reader->curr_token->type != CC_TOKEN_RBRACE)
        cc_report(reader, CC_DL_ERROR, "Missing \"}\" terminating brace after "
            "member declarations");
    cc_consume_token(reader); /* Skip closing brace */
    *type = *st_type;

    return st_type;
}

cc_type cc_parse_type(cc_reader *reader)
{
    cc_type type = {CC_TREE_TYPE};
    cc_parse_cv(reader, &type);
    type.array_size = 0;

    if (reader->curr_token->type == CC_TOKEN_KW_UNION
     || reader->curr_token->type == CC_TOKEN_KW_STRUCT
     || reader->curr_token->type == CC_TOKEN_KW_ENUM)
    {
        if (reader->curr_token->type == CC_TOKEN_KW_UNION)
            type.mode = CC_TYPE_UNION;
        else if (reader->curr_token->type == CC_TOKEN_KW_STRUCT)
            type.mode = CC_TYPE_STRUCT;
        else if (reader->curr_token->type == CC_TOKEN_KW_ENUM)
            type.mode = CC_TYPE_ENUM;
        cc_consume_token(reader);

        /* Optional identifier after enum/union/struct */
        if (reader->curr_token->type == CC_TOKEN_IDENT)
        {
            type.name = reader->curr_token->data.name;
            cc_consume_token(reader);
        } else {
            type.name = "<anonymous>";
        }

        /* Syntax of the form:
         * <struct|union|enum> <identifier> { <members> } <var-expr>; */
        if (reader->curr_token->type == CC_TOKEN_LBRACE)
            cc_parse_struct_member_decl(reader, &type);
    } else {
        if (reader->curr_token->type == CC_TOKEN_IDENT) {
            search_scope (reader->curr_token);
        }

        if (reader->curr_token->id_kind == CC_ID_TYPE) {
            /* Oversimplified for now, discards const and volatile. */
            type = *(cc_type *)reader->curr_token->decl;
            cc_consume_token (reader);
        }
        
        for ( ; reader->curr_token->type != CC_TOKEN_IDENT; reader->curr_token++)
        {
            if (reader->curr_token->type == CC_TOKEN_KW_VOID) {
                type.mode = CC_TYPE_VOID;
            } else if (reader->curr_token->type == CC_TOKEN_KW_INT) {
                if (type.mode != CC_TYPE_CHAR
                    && type.mode != CC_TYPE_SHORT
                    && type.mode != CC_TYPE_LONG) {
                    type.mode = CC_TYPE_INT;
                }
            } else if (reader->curr_token->type == CC_TOKEN_KW_SHORT) {
                type.mode = CC_TYPE_SHORT;
            } else if (reader->curr_token->type == CC_TOKEN_KW_CHAR) {
                type.mode = CC_TYPE_CHAR;
            } else if (reader->curr_token->type == CC_TOKEN_KW_LONG) {
                type.mode = CC_TYPE_LONG;
            } else if (reader->curr_token->type == CC_TOKEN_KW_FLOAT) {
                type.mode = CC_TYPE_FLOAT;
            } else if (reader->curr_token->type == CC_TOKEN_KW_DOUBLE) {
                type.mode = CC_TYPE_DOUBLE;
            } else if (reader->curr_token->type == CC_TOKEN_KW_SIGNED) {
                type.data.sign = 1;
            } else if (reader->curr_token->type == CC_TOKEN_KW_UNSIGNED) {
                if (type.mode == CC_TYPE_FLOAT || type.mode == CC_TYPE_DOUBLE
                    || type.mode == CC_TYPE_LDOUBLE || type.mode == CC_TYPE_UNION
                    || type.mode == CC_TYPE_STRUCT || type.mode == CC_TYPE_ENUM)
                    cc_report(reader, CC_DL_ERROR, "This combination of types"
                                                   "do not support sign "
                                                   "qualifiers");
                
                if (type.mode != CC_TYPE_CHAR && type.mode != CC_TYPE_SHORT
                    && type.mode != CC_TYPE_LONG && type.mode != CC_TYPE_LLONG
                    && type.mode != CC_TYPE_INT) {
                    type.mode = CC_TYPE_INT;
                }
                type.data.sign = 0;
            } else break;
        }
    }

    /* Pointers of the form <*> <cv> may come now */
    while(1)
    {
        if (reader->curr_token->type == CC_TOKEN_ASTERISK)
        {
            if (type.ptr_depth >= MAX_PTR_DEPTH)
                cc_report(reader, CC_DL_ERROR, "Pointer is too deep!");
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            cc_parse_cv(reader, &type);
            type.ptr_depth++;
        }
        else
            break;
    }
    return type;
}

/**
 * @brief Obtain a label id from a reader
 * 
 * @param reader Reader object
 * @return size_t Label id
 */
size_t cc_get_unique_id(cc_reader *reader)
{
    return ++reader->id;
}

size_t cc_get_type_size(cc_reader *reader, const cc_type *type)
{
    size_t element_size;

    if (type->ptr_depth)
        element_size = reader->ptr_bits;
    else
    {
        switch (type->mode)
        {
        case CC_TYPE_CHAR:   element_size = reader->char_bits;  break;
        case CC_TYPE_DOUBLE: element_size = reader->long_bits;  break;
        case CC_TYPE_LDOUBLE:element_size = reader->llong_bits; break;
        case CC_TYPE_FLOAT:  element_size = reader->int_bits;   break;
        case CC_TYPE_INT:    element_size = reader->int_bits;   break;
        case CC_TYPE_LLONG:  element_size = reader->llong_bits; break;
        case CC_TYPE_LONG:   element_size = reader->long_bits;  break;
        case CC_TYPE_SHORT:  element_size = reader->short_bits; break;
        case CC_TYPE_VOID:   element_size = 0;                  break;
        case CC_TYPE_STRUCT: {
            size_t i, total = 0;
            for (i = 0; i < type->data.s_or_u.n_members; i++)
                total += cc_get_type_size(reader, &type->data.s_or_u.members[i].type);
            return total;
        }
        case CC_TYPE_UNION: {
            size_t i, max = 0;
            for (i = 0; i < type->data.s_or_u.n_members; i++) {
                size_t s = cc_get_type_size(reader, &type->data.s_or_u.members[i].type);
                if (s > max) max = s;
            }
            return max;
        }
        case CC_TYPE_ENUM:
            printf("sizeof enum not supported\n"); abort();
        case CC_TYPE_FUNCTION:
            printf("sizeof function instead of func ptr\n"); abort();
        default:
            printf("Unknown type mode %x\n", type->mode); abort();
        }
    }

    /* Multiply by the number of array elements (0 means not an array). */
    if (type->array_size > 0)
        element_size *= type->array_size;

    return element_size;
}

size_t cc_get_variable_size(cc_reader *reader, const cc_variable *var)
{
    size_t len = cc_get_type_size(reader, &var->type);
    return len;
}

/**
 * @brief Parses a parameter declaration, which includes a type and a
 *        declarator.  Handles pointers, function pointers, and arrays.
 * 
 * @param reader 
 * @return cc_param 
 */
cc_param cc_parse_param_decl(cc_reader *reader)
{
    cc_param param = {CC_TREE_PARAM};
    cc_type base_type = cc_parse_type(reader);   /* get the base type (int, void, etc.) */

    /* Start with the base type; we'll modify it as we parse pointers etc. */
    param.type = base_type;
    param.type.array_size = 0;

    /* First, handle any number of asterisks (pointers) */
    while (reader->curr_token->type == CC_TOKEN_ASTERISK) {
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        /* Consume any const/volatile after the * */
        cc_parse_cv(reader, &param.type);
        /* Increase the pointer depth of the type */
        if (param.type.ptr_depth >= MAX_PTR_DEPTH)
            cc_report(reader, CC_DL_ERROR, "Pointer depth too deep");
        param.type.ptr[param.type.ptr_depth].flags = 0;  /* initialise flags */
        param.type.ptr_depth++;
    }

    /* Now check for a parenthesised declarator, e.g. (*name) or (name) */
    if (reader->curr_token->type == CC_TOKEN_LPAREN) {
        cc_consume_token(reader);   /* opening '(' */
        
        /* Inside the parentheses, there may be additional asterisks
         * (for cases like int (**func)()) */
        while (reader->curr_token->type == CC_TOKEN_ASTERISK) {
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            cc_parse_cv(reader, &param.type);
            if (param.type.ptr_depth >= MAX_PTR_DEPTH)
                cc_report(reader, CC_DL_ERROR, "Pointer depth too deep");
            param.type.ptr[param.type.ptr_depth].flags = 0;
            param.type.ptr_depth++;
        }

        /* Expect the identifier */
        if (reader->curr_token->type != CC_TOKEN_IDENT)
            cc_report(reader, CC_DL_ERROR, "Expected identifier inside declarator parentheses");
        TOKEN_GETSTR(param.name, reader->curr_token->data.name);
        cc_consume_token(reader);

        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected ')' after declarator");
        cc_consume_token(reader);   /* closing ')' */
    }
    else if (reader->curr_token->type == CC_TOKEN_IDENT) {
        /* Simple case: type name */
        TOKEN_GETSTR(param.name, reader->curr_token->data.name);
        cc_consume_token(reader);
    }
    else {
        /* Unnamed parameter (type only) is allowed */
        param.name = NULL;
    }

    /* After the declarator, handle array brackets (e.g. name[10])
     * For a parameter, arrays decay to pointers, so we ignore the size. */
    while (reader->curr_token->type == CC_TOKEN_LBRACKET) {
        cc_consume_token(reader);   /* '[' */
        while (reader->curr_token->type != CC_TOKEN_RBRACKET) {
            cc_consume_token(reader);
        }
        cc_consume_token(reader);   /* ']' */
    }

    /* Finally, handle function parentheses (e.g. name(params...) ) */
    if (reader->curr_token->type == CC_TOKEN_LPAREN) {
        cc_type ftype = param.type;            /* the type before function decoration */
        cc_type *new_type;

        /* Allocate a new type for the function and set it up */
        new_type = xcalloc(1, sizeof(cc_type));
        *new_type = ftype;                     /* start with the "return type" */
        param.type.mode = CC_TYPE_FUNCTION;
        param.type.data.f.return_type = new_type;
        param.type.data.f.params = NULL;
        param.type.data.f.n_params = 0;
        param.type.data.f.variadic = 0;
        param.type.ptr_depth = 0;  /* function sits on top, pointer depth considered part of return type */

        cc_consume_token(reader);   /* consume '(' */
        if (reader->curr_token->type == CC_TOKEN_KW_VOID
            && reader->tokens[reader->curr_token - reader->tokens + 1].type == CC_TOKEN_RPAREN) {
            /* (void) - empty parameter list */
            cc_consume_token(reader);   /* void */
        }
        else {
            cc_param inner;
            while (reader->curr_token->type != CC_TOKEN_RPAREN) {
                if (reader->curr_token->type == CC_TOKEN_ELLIPSIS) {
                    param.type.data.f.variadic = 1;
                    cc_consume_token(reader);
                    if (reader->curr_token->type != CC_TOKEN_RPAREN)
                        cc_report(reader, CC_DL_ERROR, "Expected ')' after ellipsis");
                    break;
                }
                /* Parse each parameter recursively */
                inner = cc_parse_param_decl(reader);
                inner.index = param.type.data.f.n_params;
                param.type.data.f.params = xrealloc(param.type.data.f.params,
                                        (param.type.data.f.n_params + 1) * sizeof(cc_param));
                param.type.data.f.params[param.type.data.f.n_params++] = inner;
                if (reader->curr_token->type == CC_TOKEN_COMMA)
                    cc_consume_token(reader);
                else if (reader->curr_token->type == CC_TOKEN_RPAREN)
                    break;
                else
                    cc_report(reader, CC_DL_ERROR, "Expected comma before next parameter");
            }
        }
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected ')' after function parameters");
        cc_consume_token(reader);
    }

    return param;
}

/**
 * @brief Parses a typedef declarator (handles pointers, parentheses, arrays, and function parameters)
 * 
 * @param reader      Reader object
 * @param base_type   Base type (e.g., from declspecs)
 * @param name        Output: identifier name
 * @param final_type  Output: final type after processing declarator
 */
static void cc_parse_typedef_declarator(cc_reader *reader, cc_type *base_type, char **name, cc_type *final_type)
{
    cc_type temp = *base_type;
    int has_paren = 0;

    /* First, parse any asterisks that are part of the declarator */
    while (reader->curr_token->type == CC_TOKEN_ASTERISK) {
        if (temp.ptr_depth >= MAX_PTR_DEPTH)
            cc_report(reader, CC_DL_ERROR, "Pointer depth too deep");
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        cc_parse_cv(reader, &temp);
        temp.ptr_depth++;
    }

    /* Handle parentheses for function pointers */
    if (reader->curr_token->type == CC_TOKEN_LPAREN) {
        has_paren = 1;
        cc_consume_token(reader);   /* '(' */

        /* Inside parentheses, there may be additional asterisks */
        while (reader->curr_token->type == CC_TOKEN_ASTERISK) {
            if (temp.ptr_depth >= MAX_PTR_DEPTH)
                cc_report(reader, CC_DL_ERROR, "Pointer depth too deep");
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            cc_parse_cv(reader, &temp);
            temp.ptr_depth++;
        }
    }

    /* Read the identifier */
    if (reader->curr_token->type != CC_TOKEN_IDENT) {
        cc_report(reader, CC_DL_ERROR, "Expected identifier in typedef");
    }
    *name = xstrdup(reader->curr_token->data.name);
    cc_consume_token(reader);

    /* If we had an opening parenthesis, close it */
    if (has_paren) {
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected ')' after declarator");
        cc_consume_token(reader);
    }

    /* Handle array brackets (e.g., name[10]) */
    while (reader->curr_token->type == CC_TOKEN_LBRACKET) {
        size_t dim = cc_parse_array_size(reader);
        if (temp.array_size == 0)
            temp.array_size = dim;
        else
            temp.array_size *= dim;
    }

    /* Handle function parameters (e.g., name(args...)) */
    if (reader->curr_token->type == CC_TOKEN_LPAREN) {
        cc_type *return_type;
        cc_param param;
        return_type = xmalloc(sizeof(cc_type));
        *return_type = temp;
        temp.mode = CC_TYPE_FUNCTION;
        temp.data.f.return_type = return_type;
        temp.data.f.params = NULL;
        temp.data.f.n_params = 0;
        temp.data.f.variadic = 0;
        temp.ptr_depth = 0;   /* function type itself has no pointer depth */

        cc_consume_token(reader);   /* '(' */
        if (reader->curr_token->type == CC_TOKEN_KW_VOID
            && reader->tokens[reader->curr_token - reader->tokens + 1].type == CC_TOKEN_RPAREN) {
            cc_consume_token(reader);   /* void */
        } else {
            while (reader->curr_token->type != CC_TOKEN_RPAREN) {
                if (reader->curr_token->type == CC_TOKEN_ELLIPSIS) {
                    temp.data.f.variadic = 1;
                    cc_consume_token(reader);
                    if (reader->curr_token->type != CC_TOKEN_RPAREN)
                        cc_report(reader, CC_DL_ERROR, "Expected ')' after ellipsis");
                    break;
                }
                param = cc_parse_param_decl(reader);
                param.index = temp.data.f.n_params;
                temp.data.f.params = xrealloc(temp.data.f.params,
                                    (temp.data.f.n_params + 1) * sizeof(cc_param));
                temp.data.f.params[temp.data.f.n_params++] = param;
                if (reader->curr_token->type == CC_TOKEN_COMMA)
                    cc_consume_token(reader);
                else if (reader->curr_token->type == CC_TOKEN_RPAREN)
                    break;
                else
                    cc_report(reader, CC_DL_ERROR, "Expected comma before next parameter");
            }
        }
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected ')' after function parameters");
        cc_consume_token(reader);
    }

    *final_type = temp;
}

/**
 * @brief Collects call parameters from the token stream and transforms
 * them into a call expression
 * 
 * @param reader Reader object
 * @param call Call expression
 * @return cc_expr 
 */
static void cc_parse_call_params(cc_reader *reader, cc_expr *call)
{
    while (reader->curr_token->type != CC_TOKEN_RPAREN)
    {
        cc_expr expr = cc_parse_assignment_expr (reader);
        if (reader->curr_token->type == CC_TOKEN_COMMA)
        {
            cc_consume_token(reader);
            call->data.call.params = xrealloc(call->data.call.params,
                                              (call->data.call.n_params + 1)
                                              * sizeof(cc_expr));
            call->data.call.params[call->data.call.n_params++] = expr;
            memset(&expr, 0, sizeof(expr));
            continue;
        }
        else if (reader->curr_token->type == CC_TOKEN_RPAREN)
        {
            cc_consume_token(reader);
            call->data.call.params = xrealloc(call->data.call.params,
                                              (call->data.call.n_params + 1)
                                              * sizeof(cc_expr));
            call->data.call.params[call->data.call.n_params++] = expr;
            return;
        }
        else
            cc_report(reader, CC_DL_ERROR, "Unexpected token \"%s\" inside "
                                           "call parameters",
                g_token_info[reader->curr_token->type].name);
    }
}

static int cc_resolve_symbol_1(cc_reader *reader, cc_token *tok,
                                const cc_expr *expr)
{
    size_t i;
    assert(tok->type == CC_TOKEN_IDENT);
    if (expr == NULL)
        return -1;

    for (i = 0; i < expr->data.block.n_vars; i++)
    {
        cc_variable *var = expr->data.block.vars[i];
        if (!strcmp(var->name, tok->data.name))
        {
            tok->decl = var;
            return 0;
        }
    }

    for (i = 0; i < expr->data.block.n_types; i++)
    {
        cc_type *type = expr->data.block.types[i];
        if (!strcmp(type->name, tok->data.name))
        {
            tok->id_kind = CC_ID_TYPE;
            tok->decl = type;
            return 0;
        }
    }
    return cc_resolve_symbol_1(reader, tok,
        cc_get_scoped_block(expr->data.block.parent_id));
}

/**
 * @brief Resolves a symbol, makes the token TOK either a TYPE or an IDENTIFIER
 * (I think it is VARIABLE, not IDENTIFIER)
 * depending on the given context
 * 
 * @param reader Reader object
 * @param tok Token to resolve
 */
static void cc_resolve_symbol(cc_reader *reader, cc_token *tok)
{
    assert(tok->type == CC_TOKEN_IDENT);
    if (!cc_resolve_symbol_1(reader, tok, reader->curr_block))
        return;
    
    if (!cc_resolve_symbol_1(reader, tok, reader->root_expr))
        return;
    
    cc_report(reader, CC_DL_ERROR, "Can't resolve identifier '%s' to a variable "
        "or a typename", tok->data.name);
}

#define cc_peek_token(reader) ((reader)->curr_token)

static cc_token *cc_peek_2nd_token (cc_reader *reader)
{
    if (reader->curr_token->type == CC_TOKEN_EOF) {
        return reader->curr_token;
    }

    return reader->curr_token + 1;
}

static int cc_next_token_starts_declaration (cc_reader *reader)
{
    switch (cc_peek_token (reader)->type) {
        case CC_TOKEN_IDENT:
        {
#ifdef __CC64__
            cc_token ident_tok;
#else
            cc_token ident_tok = *cc_peek_token (reader);
#endif
            search_scope (&ident_tok);
            if (ident_tok.id_kind == CC_ID_TYPE) return 1;
            
            return 0;
        }
        
        /* <type> <decl> */
        case CC_TOKEN_KW_AUTO:
        case CC_TOKEN_KW_DOUBLE:
        case CC_TOKEN_KW_FAR:
        case CC_TOKEN_KW_FLOAT:
        case CC_TOKEN_KW_INT:
        case CC_TOKEN_KW_LONG:
        case CC_TOKEN_KW_CHAR:
        case CC_TOKEN_KW_STRUCT:
        case CC_TOKEN_KW_UNION:
        case CC_TOKEN_KW_ENUM:
        case CC_TOKEN_KW_SHORT:
        case CC_TOKEN_KW_SIGNED:
        case CC_TOKEN_KW_UNSIGNED:
        case CC_TOKEN_KW_EXTERN:
        case CC_TOKEN_KW_STATIC:
        case CC_TOKEN_KW_VOLATILE:
        case CC_TOKEN_KW_VOID:
        case CC_TOKEN_KW_CONST:
        case CC_TOKEN_KW_TYPEDEF:
            return 1;
    }

    return 0;
}

/* Forward declaration of the type-name parser used by cast_expr etc */
static cc_type cc_parse_type_name(cc_reader *reader);
static int cc_is_type_keyword(cc_token_type type);

static cc_expr cc_parse_postfix_expr (cc_reader *reader)
{
    cc_expr expr = {0};
    expr.id = cc_get_unique_id(reader);

    /* Handle prefix '&' (address-of) operator */
    if (cc_peek_token(reader)->type == CC_TOKEN_AMPERSAND) {
        cc_expr operand;
        cc_consume_token(reader);   /* eat '&' */
        expr.type = CC_EXPR_ADDRESSOF;
        /* Parse the operand - allow any postfix expression that can be an lvalue */
        operand = cc_parse_postfix_expr(reader);
        if (operand.type != CC_EXPR_VARREF && operand.type != CC_EXPR_SUBSCRIPT) {
            cc_report(reader, CC_DL_ERROR, "& requires a variable or array element reference");
        }
        expr.data.addr_of.operand = xmalloc(sizeof(cc_expr));
        *expr.data.addr_of.operand = operand;
        return expr;
    }

    /* Handle unary '*' (dereference) operator */
    if (cc_peek_token(reader)->type == CC_TOKEN_ASTERISK) {
        cc_consume_token(reader);   /* eat '*' */
        expr.type = CC_EXPR_DEREF;
        expr.data.unary_op.expr = xmalloc(sizeof(cc_expr));
        *expr.data.unary_op.expr = cc_parse_cast_expr(reader);
        return expr;
    }

    /* Handle sizeof operator */
    if (cc_peek_token(reader)->type == CC_TOKEN_KW_SIZEOF) {
        cc_consume_token(reader);   /* eat 'sizeof' */

        expr.type = CC_EXPR_SIZEOF;

        /* Check if next token is '(' and the one after is a type keyword */
        if (cc_peek_token(reader)->type == CC_TOKEN_LPAREN
            && (cc_is_type_keyword(cc_peek_2nd_token(reader)->type)
                || (cc_peek_2nd_token(reader)->type == CC_TOKEN_IDENT
                    && cc_peek_2nd_token(reader)->id_kind == CC_ID_TYPE)))  /* could be a typedef */
        {
            cc_type *tp;
            cc_consume_token(reader);   /* eat '(' */
            tp = xmalloc(sizeof(cc_type));
            *tp = cc_parse_type_name(reader);
            expr.data.sizeof_expr.type = tp;
            expr.data.sizeof_expr.expr = NULL;
            if (cc_peek_token(reader)->type != CC_TOKEN_RPAREN)
                cc_report(reader, CC_DL_ERROR, "Expected ')' after sizeof type");
            cc_consume_token(reader);   /* eat ')' */
        } else {
            /* sizeof unary-expression (possibly with parentheses) */
            cc_expr *operand;
            operand = xmalloc(sizeof(cc_expr));
            *operand = cc_parse_cast_expr(reader);
            expr.data.sizeof_expr.type = NULL;
            expr.data.sizeof_expr.expr = operand;
        }
        return expr;
    }

    switch (cc_peek_token (reader)->type) {
#ifndef __CC64__
        case CC_TOKEN_IDENT: {
#ifdef __CC64__
            cc_token ident_tok;
#else
            cc_token ident_tok = *cc_peek_token (reader);
#endif
            search_scope (&ident_tok);
            
            cc_consume_token(reader);
            if (ident_tok.id_kind == CC_ID_ID && !ident_tok.decl) {
                cc_report (reader, CC_DL_ERROR, "'%s' undeclared",
                           ident_tok.data.name);
                break;
            }
            if (cc_peek_token (reader)->type == CC_TOKEN_LPAREN
                && ident_tok.id_kind == CC_ID_ID)
            {
                /* TODO: support runtime computed expressions like
                   (ptr + cum)(parm, aprm2, ...); */
                cc_variable *var;
#ifdef __CC64__
#else
                cc_consume_token(reader);
#endif

                /* Find function */
                if (TREE_TYPE (ident_tok.decl) != CC_TREE_VAR) {
                    cc_report (reader, CC_DL_ERROR,
                               "calling something other than variable is not yet supported");
                }
                var = ident_tok.decl;
                expr.type = CC_EXPR_CALL;
                expr.data.call.callee_func = var;
                expr.data.call.callee_type = var->type;
                cc_parse_call_params(reader, &expr);
                return expr;
            }
            else if (ident_tok.id_kind == CC_ID_ID)
            {
                expr.type = CC_EXPR_VARREF;
                expr.data.var_ref.var = ident_tok.decl;
                break;         /* fall through to postfix handling */
            }
            cc_report (reader, CC_DL_ERROR, "expected expression");
            break;
        }
        /* <string> ? */
        case CC_TOKEN_STRING:
            expr.type = CC_EXPR_STRING;
            expr.data.string.data = cc_peek_token (reader)->data.string;
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            return expr;
        /* <number> ? */
        case CC_TOKEN_NUMBER:
            expr.type = CC_EXPR_CONSTANT;
            expr.data._const.numval = cc_peek_token (reader)->data.numval;
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            return expr;
        /* Character constant */
        case CC_TOKEN_LITERAL:
            expr.type = CC_EXPR_CONSTANT;
            expr.data._const.numval = cc_peek_token (reader)->data.numval;
#ifdef __CC64__
#else
            cc_consume_token(reader);
#endif
            return expr;

        case CC_TOKEN_LPAREN:
            cc_consume_token(reader);
            expr = cc_parse_expression (reader);
            if (cc_peek_token (reader)->type != CC_TOKEN_RPAREN) {
                cc_report (reader, CC_DL_ERROR, "Missing terminating \")\" in "
                                                "primary expression");
            } else cc_consume_token (reader);
            return expr;

#endif
        default:
            cc_report (reader, CC_DL_ERROR, "Expected an expression but got \"%s\"",
                       g_token_info[cc_peek_token (reader)->type].name);
            return expr;
    }

    /* After parsing the primary expression, handle postfix ++, --, and [ ] */
    while (1) {
        if (cc_peek_token(reader)->type == CC_TOKEN_INCREMENT) {
            cc_expr new_expr = {0};
            new_expr.id = cc_get_unique_id(reader);
            new_expr.type = CC_EXPR_POSTINC;
            new_expr.data.unary_op.expr = xmalloc(sizeof(cc_expr));
            *new_expr.data.unary_op.expr = expr;
            expr = new_expr;
            cc_consume_token(reader);
        } else if (cc_peek_token(reader)->type == CC_TOKEN_DECREMENT) {
            cc_expr new_expr = {0};
            new_expr.id = cc_get_unique_id(reader);
            new_expr.type = CC_EXPR_POSTDEC;
            new_expr.data.unary_op.expr = xmalloc(sizeof(cc_expr));
            *new_expr.data.unary_op.expr = expr;
            expr = new_expr;
            cc_consume_token(reader);
        } else if (cc_peek_token(reader)->type == CC_TOKEN_LBRACKET) {
            cc_expr new_expr = {0};
            /* Array subscript:  a [ index ] */
            cc_consume_token(reader);   /* eat '[' */
            new_expr.id = cc_get_unique_id(reader);
            new_expr.type = CC_EXPR_SUBSCRIPT;
            /* new_expr.data.binary_op.left  = base expression */
            /* new_expr.data.binary_op.right = index expression */
            new_expr.data.binary_op.left = xmalloc(sizeof(cc_expr));
            *new_expr.data.binary_op.left = expr;       /* save the base */
            new_expr.data.binary_op.right = xmalloc(sizeof(cc_expr));
            *new_expr.data.binary_op.right = cc_parse_expression(reader); /* parse index */
            if (cc_peek_token(reader)->type != CC_TOKEN_RBRACKET) {
                cc_report(reader, CC_DL_ERROR, "Expected ']' after subscript");
            }
            cc_consume_token(reader);   /* eat ']' */
            expr = new_expr;
        } else {
            break;
        }
    }
    return expr;
}

/**
 * @brief Returns true if the given token type is a type specifier keyword.
 */
static int cc_is_type_keyword(cc_token_type type)
{
    switch (type) {
        case CC_TOKEN_KW_VOID:
        case CC_TOKEN_KW_CHAR:
        case CC_TOKEN_KW_SHORT:
        case CC_TOKEN_KW_INT:
        case CC_TOKEN_KW_LONG:
        case CC_TOKEN_KW_FLOAT:
        case CC_TOKEN_KW_DOUBLE:
        case CC_TOKEN_KW_SIGNED:
        case CC_TOKEN_KW_UNSIGNED:
        case CC_TOKEN_KW_STRUCT:
        case CC_TOKEN_KW_UNION:
        case CC_TOKEN_KW_ENUM:
        case CC_TOKEN_KW_CONST:
        case CC_TOKEN_KW_VOLATILE:
            return 1;
        default:
            return 0;
    }
}

static cc_expr cc_parse_cast_expr (cc_reader *reader)
{
#ifndef __CC64__
    cc_token_type next_type = cc_peek_2nd_token (reader)->type;

    /* A cast is ( type-name ) followed by an expression.
     * The second token can be either an identifier that resolves to a type,
     * or a type keyword (int, void, float, struct, etc.).
     */
    if (cc_peek_token (reader)->type == CC_TOKEN_LPAREN
        && (next_type == CC_TOKEN_IDENT || cc_is_type_keyword(next_type)))
    {
        int is_cast = 0;

        if (next_type == CC_TOKEN_IDENT) {
            /* Look up the identifier to see if it's a type name */
            cc_token ident_tok = *cc_peek_2nd_token (reader);
            search_scope (&ident_tok);
            if (ident_tok.id_kind == CC_ID_TYPE)
                is_cast = 1;
        } else {
            is_cast = 1;   /* it's a keyword type */
        }

        if (is_cast) {
            cc_expr expr = {0};
            expr.id = cc_get_unique_id (reader);

            cc_consume_token (reader);          /* consume '(' */
            expr.type = CC_EXPR_CAST;
            expr.data.cast.type = cc_parse_type_name(reader);   /* parse the type name */
            if (cc_peek_token (reader)->type != CC_TOKEN_RPAREN)
                cc_report (reader, CC_DL_ERROR, "Missing terminating \")\" in "
                                                "cast");
            cc_consume_token (reader);          /* consume ')' */

            expr.data.cast.expr = xcalloc (1, sizeof *expr.data.cast.expr);
            *expr.data.cast.expr = cc_parse_postfix_expr (reader);
            return expr;
        }
        /* else: not a type, fall through to postfix_expr */
    }
#endif

    return cc_parse_postfix_expr (reader);
}

static cc_expr cc_parse_binary_expr (cc_reader *reader)
{
    enum {
        PRIO_MULTIPLICATIVE = 0,
        PRIO_ADDITIVE,
        PRIO_SHIFT,
        PRIO_RELATIONAL,
        PRIO_EQUALITY,
        PRIO_AND,
        PRIO_XOR,
        PRIO_OR,
        PRIO_LOGICAL_AND,
        PRIO_LOGICAL_OR,
        PRIO_MAX
    };
    struct {
        cc_expr left;
        int type;
        int prio;
    } stack[PRIO_MAX];
    int sp = 0;

    while (1) {
        cc_expr left;
        int type, prio;

        left = cc_parse_cast_expr (reader);

        switch (cc_peek_token (reader)->type) {
            case CC_TOKEN_ASTERISK:
                type = CC_EXPR_MUL;
                prio = PRIO_MULTIPLICATIVE;
                break;

            case CC_TOKEN_DIV:
                type = CC_EXPR_DIV;
                prio = PRIO_MULTIPLICATIVE;
                break;

            case CC_TOKEN_REM:
                type = CC_EXPR_REM;
                prio = PRIO_MULTIPLICATIVE;
                break;
            
            case CC_TOKEN_PLUS:
                type = CC_EXPR_PLUS;
                prio = PRIO_ADDITIVE;
                break;

            case CC_TOKEN_MINUS:
                type = CC_EXPR_MINUS;
                prio = PRIO_ADDITIVE;
                break;

            case CC_TOKEN_LSHIFT:
                type = CC_EXPR_LSHIFT;
                prio = PRIO_SHIFT;
                break;

            case CC_TOKEN_RSHIFT:
                type = CC_EXPR_RSHIFT;
                prio = PRIO_SHIFT;
                break;

            case CC_TOKEN_LT:
                type = CC_EXPR_LT;
                prio = PRIO_RELATIONAL;
                break;

            case CC_TOKEN_GT:
                type = CC_EXPR_GT;
                prio = PRIO_RELATIONAL;
                break;

            case CC_TOKEN_LTE:
                type = CC_EXPR_LTE;
                prio = PRIO_RELATIONAL;
                break;

            case CC_TOKEN_GTE:
                type = CC_EXPR_GTE;
                prio = PRIO_RELATIONAL;
                break;

            case CC_TOKEN_EQ:
                type = CC_EXPR_EQ;
                prio = PRIO_EQUALITY;
                break;

            case CC_TOKEN_NEQ:
                type = CC_EXPR_NEQ;
                prio = PRIO_EQUALITY;
                break;

            case CC_TOKEN_AMPERSAND:
                type = CC_EXPR_BIT_AND;
                prio = PRIO_AND;
                break;

            case CC_TOKEN_BIT_XOR:
                type = CC_EXPR_BIT_XOR;
                prio = PRIO_XOR;
                break;

            case CC_TOKEN_BIT_OR:
                type = CC_EXPR_BIT_OR;
                prio = PRIO_OR;
                break;

            case CC_TOKEN_AND:
                type = CC_EXPR_AND;
                prio = PRIO_LOGICAL_AND;
                break;

            case CC_TOKEN_OR:
                type = CC_EXPR_OR;
                prio = PRIO_LOGICAL_OR;
                break;

            default:
                while (sp) {
                    cc_expr expr = {0};

                    sp--;
                    expr.id = cc_get_unique_id (reader);
                    expr.data.binary_op.left = xcalloc (1, sizeof *expr.data.binary_op.left);
                    expr.data.binary_op.right = xcalloc (1, sizeof *expr.data.binary_op.right);

                    *expr.data.binary_op.left = stack[sp].left;
                    expr.type = stack[sp].type;
                    *expr.data.binary_op.right = left;
                    left = expr;
                }
                
                return left;
        }

#ifndef __CC64__
        cc_consume_token(reader);

        while (sp && stack[sp - 1].prio <= prio) {
            cc_expr expr = {0};
            
            sp--;
            expr.id = cc_get_unique_id (reader);
            expr.data.binary_op.left = xcalloc (1, sizeof *expr.data.binary_op.left);
            expr.data.binary_op.right = xcalloc (1, sizeof *expr.data.binary_op.right);

            *expr.data.binary_op.left = stack[sp].left;
            expr.type = stack[sp].type;
            *expr.data.binary_op.right = left;
            left = expr;
        }
#endif

        stack[sp].left = left;
        stack[sp].type = type;
        stack[sp].prio = prio;
        sp++;
    }
}

static cc_expr cc_parse_conditional_expr(cc_reader *reader)
{
    cc_expr left = cc_parse_binary_expr(reader);

    if (cc_peek_token(reader)->type == CC_TOKEN_TERNARY) {
        cc_expr expr = {0};
        cc_consume_token(reader);   /* eat '?' */

        expr.id = cc_get_unique_id(reader);
        expr.type = CC_EXPR_TERNARY;

        expr.data.ternary.cond_expr = xmalloc(sizeof(cc_expr));
        *expr.data.ternary.cond_expr = left;

        expr.data.ternary.true_expr = xmalloc(sizeof(cc_expr));
        *expr.data.ternary.true_expr = cc_parse_expression(reader);

        if (cc_peek_token(reader)->type != CC_TOKEN_COLON)
            cc_report(reader, CC_DL_ERROR, "Expected ':' in conditional expression");
        cc_consume_token(reader);   /* eat ':' */

        expr.data.ternary.false_expr = xmalloc(sizeof(cc_expr));
        *expr.data.ternary.false_expr = cc_parse_conditional_expr(reader);

        return expr;
    }

    return left;
}

static cc_expr cc_parse_assignment_expr(cc_reader *reader)
{
    cc_expr left = cc_parse_conditional_expr(reader);

    /* Check for "=" or compound assignment */
    cc_expr_type assign_type = CC_EXPR_NONE;
    cc_expr_type binary_op = CC_EXPR_NONE;

    switch (reader->curr_token->type) {
        case CC_TOKEN_ASSIGN:   assign_type = CC_EXPR_ASSIGN; break;
        case CC_TOKEN_ASPLUS:   assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_PLUS; break;
        case CC_TOKEN_ASMINUS:  assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_MINUS; break;
        case CC_TOKEN_ASMUL:    assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_MUL; break;
        case CC_TOKEN_ASDIV:    assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_DIV; break;
        case CC_TOKEN_ASREM:    assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_REM; break;
        case CC_TOKEN_ASLSHIFT: assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_LSHIFT; break;
        case CC_TOKEN_ASRSHIFT: assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_RSHIFT; break;
        case CC_TOKEN_BIT_ASAND:assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_BIT_AND; break;
        case CC_TOKEN_BIT_ASOR: assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_BIT_OR; break;
        case CC_TOKEN_BIT_ASXOR:assign_type = CC_EXPR_ASSIGN_OP; binary_op = CC_EXPR_BIT_XOR; break;
        default: break;
    }

    if (assign_type != CC_EXPR_NONE)
    {
        cc_expr expr = {0};
        expr.type = assign_type;
        expr.id = cc_get_unique_id(reader);

        cc_consume_token(reader);   /* consume the operator token */

        if (assign_type == CC_EXPR_ASSIGN) {
            expr.data.binary_op.left = xmalloc(sizeof(cc_expr));
            *expr.data.binary_op.left = left;
            expr.data.binary_op.right = xmalloc(sizeof(cc_expr));
            *expr.data.binary_op.right = cc_parse_assignment_expr(reader);
        } else {
            /* compound assignment */
            expr.data.assign_op.left = xmalloc(sizeof(cc_expr));
            *expr.data.assign_op.left = left;
            expr.data.assign_op.oper = binary_op;
            expr.data.assign_op.right = xmalloc(sizeof(cc_expr));
            *expr.data.assign_op.right = cc_parse_assignment_expr(reader);
        }
        return expr;
    }

    return left;
}

static cc_expr cc_parse_condition(cc_reader *reader, cc_token_type stop_type)
{
    /* Parse a full expression (may include assignments, relationals, etc.) */
    cc_expr expr = cc_parse_expression(reader);

    if (reader->curr_token->type != stop_type) {
        cc_report(reader, CC_DL_ERROR,
                  "Expected '%s' after condition but got '%s'",
                  g_token_info[stop_type].name,
                  g_token_info[reader->curr_token->type].name);
    }
    cc_consume_token(reader);   /* consume the stop token (usually ')') */

    return expr;
}

cc_expr cc_parse_expression (cc_reader *reader)
{
    return cc_parse_assignment_expr (reader);
}

/**
 * @brief Parses statement inside compound statement
 * 
 * @param reader Reader object
 * @return cc_expr Expression resulting from parsing
 */
cc_expr cc_parse_statement(cc_reader *reader)
{
    cc_expr expr = {0};
    expr.id = cc_get_unique_id(reader);
    /* <expr> ; */
    if (reader->curr_token->type == CC_TOKEN_SEMICOLON)
    {
        cc_consume_token(reader);
        return expr;
    }
    /* <block> {} <block-end> */
    else if (reader->curr_token->type == CC_TOKEN_LBRACE)
    {
#ifdef __CC64__
        return expr;
#else
        return cc_parse_compound_statement (reader);
#endif
    }
    /* return <expr> ; */
    else if (reader->curr_token->type == CC_TOKEN_KW_RETURN)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        expr.type = CC_EXPR_RETURN;
        /* Check for empty return (just ';') */
        if (reader->curr_token->type == CC_TOKEN_SEMICOLON)
        {
            expr.data.ret.ret_expr = NULL;
            cc_consume_token(reader);  /* consume the semicolon */
            return expr;
        }
        else
        {
            expr.data.ret.ret_expr = xcalloc(1, sizeof(cc_expr));
#ifdef __CC64__
#else
            *expr.data.ret.ret_expr = cc_parse_expression(reader);
#endif
            /* After expression, expect semicolon */
            if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
                cc_report(reader, CC_DL_ERROR, "Expected ';' after return statement");
            cc_consume_token(reader);
            return expr;
        }
    }
    /* break ; */
    else if (reader->curr_token->type == CC_TOKEN_KW_BREAK)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        if (reader->break_label[0] == '\0')
            cc_report(reader, CC_DL_ERROR, "break statement not inside a loop or switch");
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
            cc_report(reader, CC_DL_ERROR, "Expected ';' after break");
        cc_consume_token(reader);
        expr.type = CC_EXPR_BREAK;
        strcpy(expr.data.break_label, reader->break_label);
        return expr;
    }
    /* if ( <expr> ) <block> */
    else if (reader->curr_token->type == CC_TOKEN_KW_IF)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        if (reader->curr_token->type != CC_TOKEN_LPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected \"(\" after if block");
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        expr.type = CC_EXPR_IF;
        expr.data.if_else.cond_expr = xcalloc (1, sizeof(cc_expr));
#ifdef __CC64__
#else
        *expr.data.if_else.cond_expr = cc_parse_condition(reader,
                                                          CC_TOKEN_RPAREN);
#endif
        /* Multiline block */
        expr.data.if_else.body_expr = xcalloc (1,sizeof(cc_expr));
        if (reader->curr_token->type == CC_TOKEN_LBRACE)
#ifdef __CC64__
;
#else
            *expr.data.if_else.body_expr = cc_parse_compound_statement (reader);
#endif
        /* Single line block */
        else
#ifdef __CC64__
#else
            *expr.data.if_else.body_expr = cc_parse_statement(reader);
#endif

        /* Check for else */
        if (reader->curr_token->type == CC_TOKEN_KW_ELSE) {
            cc_consume_token(reader);   /* consume 'else' */
            expr.data.if_else.else_expr = xcalloc(1, sizeof(cc_expr));
            if (reader->curr_token->type == CC_TOKEN_LBRACE)
                *expr.data.if_else.else_expr = cc_parse_compound_statement(reader);
            else
                *expr.data.if_else.else_expr = cc_parse_statement(reader);
        } else {
            expr.data.if_else.else_expr = NULL;
        }

        return expr;
    }
    /* while ( <cond> ) <body> */
    else if (reader->curr_token->type == CC_TOKEN_KW_WHILE)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume 'while' */
#endif
        if (reader->curr_token->type != CC_TOKEN_LPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected \"(\" after while");
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume '(' */
#endif
        expr.type = CC_EXPR_WHILE;
        expr.data.if_else.cond_expr = xcalloc(1, sizeof(cc_expr));
#ifdef __CC64__
#else
        *expr.data.if_else.cond_expr = cc_parse_condition(reader,
                                                          CC_TOKEN_RPAREN);
#endif

        /* Allocate the body and reserve an id for the loop */
        expr.data.if_else.body_expr = xcalloc(1, sizeof(cc_expr));
        {
            size_t loop_id = cc_get_unique_id(reader);   /* reserve an id */
            char old_break[32];
            strcpy(old_break, reader->break_label);
            sprintf(reader->break_label, "L%lu_end", (unsigned long)loop_id);

            if (reader->curr_token->type == CC_TOKEN_LBRACE)
#ifdef __CC64__
;
#else
                *expr.data.if_else.body_expr = cc_parse_compound_statement(reader);
#endif
            else
#ifdef __CC64__
#else
                *expr.data.if_else.body_expr = cc_parse_statement(reader);
#endif

            strcpy(reader->break_label, old_break);

            /* Force the body expression's id to the reserved one,
               so the code generator uses the same label for the loop end. */
            expr.data.if_else.body_expr->id = loop_id;
        }
        return expr;
    }
    /* do <body> while ( <cond> ) ; */
    else if (reader->curr_token->type == CC_TOKEN_KW_DO)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume 'do' */
#endif
        expr.type = CC_EXPR_DO;

        /* Allocate body and reserve an id for the loop */
        expr.data.if_else.body_expr = xcalloc(1, sizeof(cc_expr));
        {
            size_t loop_id = cc_get_unique_id(reader);
            char old_break[32];
            strcpy(old_break, reader->break_label);
            sprintf(reader->break_label, "L%lu_end", (unsigned long)loop_id);

            if (reader->curr_token->type == CC_TOKEN_LBRACE)
#ifdef __CC64__
;
#else
                *expr.data.if_else.body_expr = cc_parse_compound_statement(reader);
#endif
            else
#ifdef __CC64__
#else
                *expr.data.if_else.body_expr = cc_parse_statement(reader);
#endif

            if (reader->curr_token->type != CC_TOKEN_KW_WHILE)
                cc_report(reader, CC_DL_ERROR, "Expected \"while\" after do body");
#ifdef __CC64__
#else
            cc_consume_token(reader); /* consume 'while' */
#endif
            strcpy(reader->break_label, old_break);

            /* Force the body expression's id to the reserved one */
            expr.data.if_else.body_expr->id = loop_id;
        }

        if (reader->curr_token->type != CC_TOKEN_LPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected \"(\" after do-while");
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume '(' */
#endif
        expr.data.if_else.cond_expr = xcalloc(1, sizeof(cc_expr));
#ifdef __CC64__
#else
        *expr.data.if_else.cond_expr = cc_parse_condition(reader,
                                                          CC_TOKEN_RPAREN);
#endif
        if (reader->curr_token->type == CC_TOKEN_SEMICOLON)
#ifdef __CC64__
;
#else
            cc_consume_token(reader);
#endif
        return expr;
    }
    /* for ( <init> ; <cond> ; <post> ) <body> */
    else if (reader->curr_token->type == CC_TOKEN_KW_FOR)
    {
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume 'for' */
#endif
        if (reader->curr_token->type != CC_TOKEN_LPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected \"(\" after for");
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume '(' */
#endif
        expr.type = CC_EXPR_FOR;
        expr.data.for_loop.init_expr = xcalloc(1, sizeof(cc_expr));
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
        {
#ifdef __CC64__
#else
            *expr.data.for_loop.init_expr = cc_parse_expression(reader);
#endif
        }
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
            cc_report(reader, CC_DL_ERROR, "Expected \";\" after for init");
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume first ';' */
#endif
        expr.data.for_loop.cond_expr = xcalloc(1, sizeof(cc_expr));
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON)
        {
#ifdef __CC64__
#else
            *expr.data.for_loop.cond_expr = cc_parse_condition(reader,
                                                               CC_TOKEN_SEMICOLON);
#endif
        }
        else
        {
            /* empty condition = always true */
            expr.data.for_loop.cond_expr->type = CC_EXPR_CONSTANT;
            expr.data.for_loop.cond_expr->data._const.numval = 1;
#ifdef __CC64__
#else
            cc_consume_token(reader); /* consume second ';' */
#endif
        }
        expr.data.for_loop.post_expr = xcalloc(1, sizeof(cc_expr));
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
        {
#ifdef __CC64__
#else
            *expr.data.for_loop.post_expr = cc_parse_expression(reader);
#endif
        }
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Expected \")\" after for post");
#ifdef __CC64__
#else
        cc_consume_token(reader); /* consume ')' */
#endif

        /* Allocate body expression NOW for break label */
        expr.data.for_loop.body_expr = xcalloc(1, sizeof(cc_expr));
        /* The for-loop code generator uses the loop expression's own id
           for the end label, not the body's id. */
        {
            char old_break[32];
            strcpy(old_break, reader->break_label);
            sprintf(reader->break_label, "L%lu_end", (unsigned long)expr.id);

            if (reader->curr_token->type == CC_TOKEN_LBRACE)
#ifdef __CC64__
;
#else
                *expr.data.for_loop.body_expr = cc_parse_compound_statement(reader);
#endif
            else
#ifdef __CC64__
#else
                *expr.data.for_loop.body_expr = cc_parse_statement(reader);
#endif

            strcpy(reader->break_label, old_break);
        }
        return expr;
    }
#ifdef __CC64__
    return expr;
#else
    expr = cc_parse_expression (reader);
    if (cc_peek_token (reader)->type != CC_TOKEN_SEMICOLON) {
        cc_report (reader, CC_DL_ERROR, "Expected a semicolon but got \"%s\"",
                   g_token_info[cc_peek_token (reader)->type].name);
    }
    cc_consume_token (reader);
    return expr;
#endif
}

/**
 * @brief Parses a compound statement
 * 
 * @param reader Reader object
 * @return cc_expr Block expression
 */
static cc_expr cc_parse_compound_statement (cc_reader *reader)
{
    cc_expr *old_block = reader->curr_block;
    cc_expr expr = {0};
    expr.id = cc_get_unique_id(reader);
    expr.type = CC_EXPR_BLOCK;
    if (reader->curr_token->type != CC_TOKEN_LBRACE)
        cc_report(reader, CC_DL_ERROR, "Expected a brace \"{\"");
#ifdef __CC64__
#else
    cc_consume_token(reader);
#endif
    expr.data.block.parent_id = reader->curr_block->id; /* Set parent rel */
    expr.data.block.stack_depth = 0;
    if (old_block != reader->root_expr)
    {
        expr.data.block.stack_depth = old_block->data.block.n_vars * 4;
                                      + old_block->data.block.stack_depth;
    }
    reader->curr_block = &expr; /* Temporarily set new block */
    enter_scope ();
    while (reader->curr_token->type != CC_TOKEN_RBRACE)
    {
        expr.data.block.exprs = xrealloc(expr.data.block.exprs,
                                        (expr.data.block.n_exprs + 1)
                                        * sizeof(cc_expr));
        if (cc_next_token_starts_declaration (reader)) {
            expr.data.block.exprs[expr.data.block.n_exprs++]
                = cc_parse_declaration_or_fndef (reader, 0);
        } else {
            expr.data.block.exprs[expr.data.block.n_exprs++]
                = cc_parse_statement(reader); /* Save statement into block */
        }
        if (reader->curr_token->type == CC_TOKEN_EOF)
            cc_report(reader, CC_DL_ERROR, "Expected a brace \"}\"");
    }
    exit_scope ();
    reader->curr_block = old_block; /* Restore old block */
    cc_add_scoped_block(expr); /* Save a copy of the block into the scoped
                                * block list so we will have access to the
                                * symbols */
#ifdef __CC64__
#else
    cc_consume_token(reader);
#endif
    return expr;
}

static void cc_delete_redundant(cc_reader *reader, const cc_expr *expr)
{

}

static cc_type *cc_parse_struct_union_enum (cc_reader *reader)
{
    cc_type type = {CC_TREE_TYPE};
    type.array_size = 0;
    
    if (reader->curr_token->type == CC_TOKEN_KW_UNION)
        type.mode = CC_TYPE_UNION;
    else if (reader->curr_token->type == CC_TOKEN_KW_STRUCT)
        type.mode = CC_TYPE_STRUCT;
    else if (reader->curr_token->type == CC_TOKEN_KW_ENUM)
        type.mode = CC_TYPE_ENUM;
    cc_consume_token (reader);

    /* Optional identifier after enum/union/struct */
    if (reader->curr_token->type == CC_TOKEN_IDENT) {
        type.name = reader->curr_token->data.name;
        cc_consume_token (reader);
    } else {
        type.name = "<anonymous>";
    }

    /* Syntax of the form:
     * <struct|union|enum> <identifier> { <members> } <var-expr>; */
    if (reader->curr_token->type == CC_TOKEN_LBRACE)
        return cc_parse_struct_member_decl (reader, &type);

    {
        cc_type *copy = pxmalloc (sizeof type);
        *copy = type;
        return copy;
    }
}

static int is_keyword (cc_token_type type)
{
    if (type >= CC_TOKEN_KW && type < CC_TOKEN_EOF) return 1;
    return 0;
}

enum type_decide {
    TYPE_DECIDE_NONE,
    TYPE_DECIDE_VOID,
    TYPE_DECIDE_CHAR,
    TYPE_DECIDE_INT,
    TYPE_DECIDE_FLOAT,
    TYPE_DECIDE_DOUBLE,
    TYPE_DECIDE_OTHER
};

typedef struct cc_declspecs {
    enum type_decide type_decide;
    int storage_class;

    int short_yes : 1;
    int long_yes : 1;
    int long_long_yes : 1;
    int signed_yes : 1;
    int unsigned_yes : 1;
    
    int const_yes : 1;
    int volatile_yes : 1;

    struct cc_type *type;
} cc_declspecs;

static void declspecs_add_storage_class (cc_reader *reader,
                                         cc_declspecs *specs,
                                         cc_token_type type)
{
#define CC_TOKEN_NONE 0 /* Currently CC_TOKEN_ASSIGN but that is fine because it cannot be used here.*/
    if (specs->storage_class != CC_TOKEN_NONE) {
        if (specs->storage_class == type) {
            cc_report (reader, CC_DL_ERROR,
                       "duplicate storage class");
        } else {
            cc_report (reader, CC_DL_ERROR,
                       "multiple storage classes in declaration specifiers");
        }
    } else {
        specs->storage_class = type;
    }
}

static void declspecs_add_type_tree (cc_reader *reader,
                                     cc_declspecs *specs,
                                     struct cc_type *tree)
{
    specs->type = tree;
    specs->type_decide = TYPE_DECIDE_OTHER;
}

static void declspecs_add_type (cc_reader *reader,
                                cc_declspecs *specs,
                                cc_token_type type)
{
    /* +++Add checks to exclude 'short' and 'long', 'long' and 'void', 'void' and 'int' etc. */
    if (specs->type) {
        cc_report (reader, CC_DL_ERROR, "two or more data types in declaration specifiers");
    }
    switch (type) {
        case CC_TOKEN_KW_SHORT:
            specs->short_yes = 1;
            break;
        
        case CC_TOKEN_KW_LONG:
            if (specs->long_long_yes) {
                cc_report (reader, CC_DL_ERROR,
                           "'long long long' is not yet supported");
            }
            if (specs->long_yes) {
                specs->long_long_yes = 1;
            }
            specs->long_yes = 1;
            break;
        
        case CC_TOKEN_KW_SIGNED:
            specs->signed_yes = 1;
            break;
        
        case CC_TOKEN_KW_UNSIGNED:
            specs->unsigned_yes = 1;
            break;
        
        case CC_TOKEN_KW_VOID:
            specs->type_decide = TYPE_DECIDE_VOID;
            break;
        
        case CC_TOKEN_KW_CHAR:
            specs->type_decide = TYPE_DECIDE_CHAR;
            break;
        
        case CC_TOKEN_KW_INT:
            specs->type_decide = TYPE_DECIDE_INT;
            break;
        
        case CC_TOKEN_KW_FLOAT:
            specs->type_decide = TYPE_DECIDE_FLOAT;
            break;

        case CC_TOKEN_KW_DOUBLE:
            specs->type_decide = TYPE_DECIDE_DOUBLE;
            break;
    }
}

static void declspecs_add_qualifier (cc_reader *reader,
                                     cc_declspecs *specs,
                                     cc_token_type type)
{
    if (type == CC_TOKEN_KW_CONST) {
        if (specs->const_yes) cc_report (reader, CC_DL_WARNING, "Redundant qualifier");
        specs->const_yes = 1;
    } else if (reader->curr_token->type == CC_TOKEN_KW_VOLATILE) {
        if (specs->volatile_yes) cc_report (reader, CC_DL_WARNING, "Redundant qualifier");
        specs->volatile_yes = 1;
    }
}

static void declspecs_finish (cc_reader *reader,
                              cc_declspecs *specs)
{
    /* +++The correct way to do this is to have already prepared built-in types
     * (such as one for 'unsigned long long int') and then choose
     * based on type_decide and long_long_yes and unsigned_yes etc.
     * a pointer to unsigned_long_long_int_tree for specs->type
     * instead of generating new types every time.
     */
    cc_type type = {CC_TREE_TYPE};

    if (specs->type) return;
    
    if (specs->const_yes) type.ptr[type.ptr_depth].flags |= CC_PTRINFO_CONST;
    if (specs->volatile_yes) type.ptr[type.ptr_depth].flags |= CC_PTRINFO_VOLATILE;
    /* DO NOT advance ptr_depth here -- that belongs after a '*' in the declarator */
    type.array_size = 0;

    if (specs->type_decide == TYPE_DECIDE_NONE) {
        if (specs->short_yes || specs->long_yes
            || specs->signed_yes || specs->unsigned_yes) {
            specs->type_decide = TYPE_DECIDE_INT;
        } else {
            cc_report (reader, CC_DL_WARNING, "type defaults to 'int'");
            specs->type_decide = TYPE_DECIDE_INT;
        }
    }

    switch (specs->type_decide) {
        case TYPE_DECIDE_VOID:
            type.mode = CC_TYPE_VOID;
            break;
        
        case TYPE_DECIDE_CHAR:
            type.mode = CC_TYPE_CHAR;
            break;
        
        case TYPE_DECIDE_INT:
            if (specs->long_long_yes) {
                type.mode = CC_TYPE_LLONG;
            } else if (specs->long_yes) {
                type.mode = CC_TYPE_LONG;
            } else if (specs->short_yes) {
                type.mode = CC_TYPE_SHORT;
            } else {
                type.mode = CC_TYPE_INT;
            }
            break;
        
        case TYPE_DECIDE_FLOAT:
            type.mode = CC_TYPE_FLOAT;;
            break;
        
        case TYPE_DECIDE_DOUBLE:
            type.mode = CC_TYPE_DOUBLE;
            break;
        
    }

    if (specs->signed_yes) type.data.sign = 1;
    if (specs->unsigned_yes) type.data.sign = 0;

    specs->type = pxmalloc (sizeof type);
    *specs->type = type;
}

/* Handles declaration specifiers - the first part ("int") of "int *abc;".
 * Pointers ('*') are part of declarator and should be handled separately.
 */
static void cc_parse_declspecs (cc_reader *reader, cc_declspecs *specs)
{
    int seen_type = 0;

    while (cc_peek_token (reader)->type == CC_TOKEN_IDENT
           || is_keyword (cc_peek_token (reader)->type)) {
        if (cc_peek_token (reader)->type == CC_TOKEN_IDENT) {
            cc_token *token;
            
            if (seen_type) return;

            token = cc_peek_token (reader);
            search_scope (token);
            if (token->id_kind == CC_ID_ID) return;

            seen_type = 1;
            declspecs_add_type_tree (reader, specs, token->decl);
            cc_consume_token (reader);
            continue;
        }

        switch (cc_peek_token (reader)->type) {
            case CC_TOKEN_KW_AUTO:
            case CC_TOKEN_KW_EXTERN:
            case CC_TOKEN_KW_STATIC:
            case CC_TOKEN_KW_TYPEDEF:
            case CC_TOKEN_KW_INLINE:
                declspecs_add_storage_class (reader, specs, cc_peek_token (reader)->type);
                cc_consume_token (reader);
                break;

            case CC_TOKEN_KW_VOID:
            case CC_TOKEN_KW_CHAR:
            case CC_TOKEN_KW_SHORT:
            case CC_TOKEN_KW_INT:
            case CC_TOKEN_KW_LONG:
            case CC_TOKEN_KW_FLOAT:
            case CC_TOKEN_KW_DOUBLE:   
            case CC_TOKEN_KW_SIGNED:
            case CC_TOKEN_KW_UNSIGNED:
                seen_type = 1;
                declspecs_add_type (reader, specs, cc_peek_token (reader)->type);
                cc_consume_token (reader);
                break;

            case CC_TOKEN_KW_STRUCT:
            case CC_TOKEN_KW_UNION:
            case CC_TOKEN_KW_ENUM:
                seen_type = 1;
                declspecs_add_type_tree (reader, specs, cc_parse_struct_union_enum (reader));
                break;

            case CC_TOKEN_KW_CONST:
            case CC_TOKEN_KW_VOLATILE:
                declspecs_add_qualifier (reader, specs, cc_peek_token (reader)->type);
                cc_consume_token (reader);
                break;
        }
    }
}

/**
 * @brief Parses a type-name (for casts) - specifiers and pointers only, no identifier.
 * 
 * @param reader 
 * @return cc_type 
 */
static cc_type cc_parse_type_name(cc_reader *reader)
{
    cc_declspecs specs = {0};
    cc_type type;
    cc_parse_declspecs(reader, &specs);
    declspecs_finish(reader, &specs);

    type = *specs.type;

    /* Parse pointers */
    while (reader->curr_token->type == CC_TOKEN_ASTERISK) {
#ifdef __CC64__
#else
        cc_consume_token(reader);
#endif
        cc_parse_cv(reader, &type);
        if (type.ptr_depth >= MAX_PTR_DEPTH)
            cc_report(reader, CC_DL_ERROR, "Pointer depth too deep");
        type.ptr[type.ptr_depth].flags = 0;
        type.ptr_depth++;
    }

    return type;
}

static cc_variable cc_parse_variable (cc_reader *reader, cc_declspecs *specs)
{
    cc_variable var = {CC_TREE_VAR};
    var.linkage = CC_LINKAGE_AUTO;
    
    if (specs->storage_class == CC_TOKEN_KW_EXTERN) {
        var.linkage = CC_LINKAGE_EXTERN;
    } else if (specs->storage_class == CC_TOKEN_KW_STATIC) {
        var.linkage = CC_LINKAGE_STATIC;
    } else if (specs->storage_class == CC_TOKEN_KW_INLINE){
        var.linkage = CC_LINKAGE_INLINE;
    } else if (specs->storage_class == CC_TOKEN_KW_AUTO) {
        var.linkage = CC_LINKAGE_AUTO;
    }

    /* Now get the type. */
    {
        cc_type type = *specs->type;

        /* Pointers of the form <*> <cv> may come now. */
        while(1)
        {
            if (reader->curr_token->type == CC_TOKEN_ASTERISK)
            {
                if (type.ptr_depth >= MAX_PTR_DEPTH)
                    cc_report(reader, CC_DL_ERROR, "Pointer is too deep!");
#ifdef __CC64__
#else
                cc_consume_token(reader);
#endif
                cc_parse_cv(reader, &type);
                type.ptr_depth++;
            }
            else
                break;
        }
        
        var.type = type;
    }
    
    if (reader->curr_token->type == CC_TOKEN_IDENT)
    {
        TOKEN_GETSTR(var.name, reader->curr_token->data.name);
        cc_consume_token(reader);
    }

    /* Parse array dimensions (local declarations only). */
    while (reader->curr_token->type == CC_TOKEN_LBRACKET) {
        size_t dim = cc_parse_array_size(reader);
        /* For simplicity we store only the first dimension. */
        if (var.type.array_size == 0)
            var.type.array_size = dim;
        else
            var.type.array_size *= dim;   /* crude multi-dim support */
    }

    if (reader->curr_token->type == CC_TOKEN_LPAREN) /* Function arguments */
    {
        cc_param param;
        /* Make current type be the return type */
        var.type.data.f.return_type = xcalloc (1, sizeof(cc_type));
        *var.type.data.f.return_type = var.type;
        var.type.data.f.return_type->data.f.return_type = NULL;
        var.type.data.f.params = NULL;
        var.type.data.f.n_params = 0;
        var.type.data.f.variadic = 0;
        var.type.mode = CC_TYPE_FUNCTION;
        cc_consume_token(reader);
        if (cc_peek_token (reader)->type == CC_TOKEN_KW_VOID
            && cc_peek_2nd_token (reader)->type == CC_TOKEN_RPAREN) {
            /* a single void is ignored */
            cc_consume_token(reader);
        }
        while (reader->curr_token->type != CC_TOKEN_RPAREN)
        {
            if (reader->curr_token->type == CC_TOKEN_ELLIPSIS)
            {
                var.type.data.f.variadic = 1;
                cc_consume_token(reader);
                if (reader->curr_token->type != CC_TOKEN_RPAREN)
                    cc_report(reader, CC_DL_ERROR, "Expected a \")\" "
                                                  "immediately after ellipsis"
                                                  "");
                break;
            }
            param = cc_parse_param_decl(reader);
            param.index = var.type.data.f.n_params;
            var.type.data.f.params = xrealloc(var.type.data.f.params,
                                            (var.type.data.f.n_params + 1)
                                            * sizeof(cc_param));
            var.type.data.f.params[var.type.data.f.n_params++] = param;
            if (reader->curr_token->type == CC_TOKEN_COMMA)
                cc_consume_token(reader);
            else if (reader->curr_token->type == CC_TOKEN_RPAREN)
                break;
            else
                cc_report(reader, CC_DL_ERROR, "Expected a comma after "
                    "parameter declaration but got \"%s\" instead",
                    g_token_info[reader->curr_token->type].name);
        }
        if (reader->curr_token->type != CC_TOKEN_RPAREN)
            cc_report(reader, CC_DL_ERROR, "Unterminated \")\" in function"
                                           "argument declaration");
        cc_consume_token(reader);
    }

    /* if we hit a semicolon or brace, and there was no extern keyword,
       and this is a function, then we now assume extern */
    if ((reader->curr_token->type == CC_TOKEN_SEMICOLON
         || reader->curr_token->type == CC_TOKEN_LBRACE)
        && (var.type.mode == CC_TYPE_FUNCTION)
        && (var.linkage == CC_LINKAGE_AUTO)
       )
    {
        var.linkage = CC_LINKAGE_EXTERN;
    }

    /* Check for an initializer */
    if (reader->curr_token->type == CC_TOKEN_ASSIGN) {
        var.init_expr = xmalloc(sizeof(cc_expr));
        cc_consume_token(reader);   /* consume '=' */
        if (reader->curr_token->type == CC_TOKEN_LBRACE) {
            /* Brace-enclosed initializer. For now, support only {0}. */
            cc_consume_token(reader);  /* consume '{' */
            if (reader->curr_token->type != CC_TOKEN_NUMBER ||
                reader->curr_token->data.numval != 0) {
                cc_report(reader, CC_DL_ERROR,
                          "Only {0} initializer is currently supported");
            }
            cc_consume_token(reader);  /* consume the 0 */
            if (reader->curr_token->type != CC_TOKEN_RBRACE) {
                cc_report(reader, CC_DL_ERROR,
                          "Expected '}' after initializer value");
            }
            cc_consume_token(reader);  /* consume '}' */
            var.init_expr->type = CC_EXPR_CONSTANT;
            var.init_expr->data._const.numval = 0;
        } else {
            *var.init_expr = cc_parse_assignment_expr(reader);
        }
    } else {
        var.init_expr = NULL;
    }

    /* Now, for normal variables we could end, or we could abort */
    if (reader->curr_token->type == CC_TOKEN_LBRACE
     || reader->curr_token->type == CC_TOKEN_ASSIGN
     || reader->curr_token->type == CC_TOKEN_SEMICOLON)
        return var;

    cc_report(reader, CC_DL_ERROR, "Unexpected token \"%s\" on declaration",
              g_token_info[reader->curr_token->type].name);
}

static cc_expr cc_parse_declaration_or_fndef (cc_reader *reader, int fndef_allowed)
{
    cc_expr expr = {0};
    cc_declspecs specs = {0};
    cc_type s_type;
    cc_type decl_type;
    char *name;
    int first_pass;
    int done;
    size_t dim;
    cc_type *new_type;
    
    expr.id = cc_get_unique_id (reader);

    if (!cc_next_token_starts_declaration (reader)) {
        cc_report (reader, CC_DL_ERROR, "Expected a declaration but got \"%s\"",
                   g_token_info[cc_peek_token (reader)->type].name);
    }   

    cc_parse_declspecs (reader, &specs);
    declspecs_finish (reader, &specs);

    if (specs.storage_class == CC_TOKEN_KW_TYPEDEF) {

        /* First, parse the base type with any pointers that are part of the
           declarator of the first declarator (this matches the existing code
           that gave us s_type). */
        {
            cc_type type = *specs.type;

            /* Pointers of the form <*> <cv> may come now after declaration specifiers. */
            while(1)
            {
                if (reader->curr_token->type == CC_TOKEN_ASTERISK)
                {
                    if (type.ptr_depth >= MAX_PTR_DEPTH)
                        cc_report(reader, CC_DL_ERROR, "Pointer is too deep!");
#ifdef __CC64__
#else
                    cc_consume_token(reader);
#endif
                    cc_parse_cv(reader, &type);
                    type.ptr_depth++;
                }
                else
                    break;
            }
            
            s_type = type;
        }

        /* Now parse a comma-separated list of declarators */
        first_pass = 1;
        done = 0;
        do {
            cc_type final_type;
            char *name;
            cc_type base_type = s_type;

            /* For the first declarator, we already consumed some tokens
               when building s_type. For subsequent declarators, the loop
               will continue with the next token after a comma. */
            if (first_pass) {
                first_pass = 0;
            } else {
                /* we are already positioned after the comma, so nothing extra */
                ;
            }

            /* Parse the declarator using the typedef helper */
            cc_parse_typedef_declarator(reader, &base_type, &name, &final_type);

            if (name == NULL) {
                cc_report(reader, CC_DL_ERROR, "Expected identifier in typedef");
            }

            new_type = cc_add_type(reader);
            *new_type = final_type;
            new_type->name = name;
            add_to_scope(name, new_type);

            /* If the next token is a comma, continue to next declarator */
            if (reader->curr_token->type == CC_TOKEN_COMMA) {
                cc_consume_token(reader);
                continue;
            } else {
                break;
            }
        } while (1);

        /* After all declarators, expect a semicolon */
        if (reader->curr_token->type != CC_TOKEN_SEMICOLON) {
            cc_report(reader, CC_DL_ERROR, "Expected semicolon after typedef");
        }
        cc_consume_token(reader);

        return expr;
    } else {
        cc_variable s_var, *var;
#ifdef __CC64__
#else
        s_var = cc_parse_variable (reader, &specs);
        if (s_var.name == NULL) {
            /* Declaration without declarator (variable name) is allowed. */
            if (cc_peek_token (reader)->type != CC_TOKEN_SEMICOLON) {
                cc_report (reader, CC_DL_ERROR, "Expected a semicolon but got \"%s\"",
                           g_token_info[cc_peek_token (reader)->type].name);
            }
            cc_consume_token (reader);
            return expr;
        }
#endif
        expr.type = CC_EXPR_DECL;
        var = expr.data.decl.var = cc_add_variable(reader); /* Add to list of variables */
        *var = s_var;
        add_to_scope (var->name, var);
        var->block_offset = (reader->curr_block->data.block.n_vars - 1) * 4;

        /* Now fuck you and make a good parsing of that lbrace */
        if (cc_peek_token (reader)->type == CC_TOKEN_LBRACE)
        {
            if (!fndef_allowed) {
                cc_report (reader, CC_DL_WARNING, "nested functions are not allowed");
            }
            entering_function = &expr;
            var->block_expr = xcalloc (1, sizeof(cc_expr));
#ifdef __CC64__
#else
            *var->block_expr = cc_parse_compound_statement (reader);
#endif
        } else {
            if (cc_peek_token (reader)->type != CC_TOKEN_SEMICOLON) {
                cc_report (reader, CC_DL_ERROR, "Expected a semicolon but got \"%s\"",
                           g_token_info[cc_peek_token (reader)->type].name);
            }
            cc_consume_token (reader);
        }
        return expr;
    }
}

static cc_expr cc_parse_external_declaration (cc_reader *reader)
{
#ifndef __CC64__
    if (cc_peek_token (reader)->type == CC_TOKEN_SEMICOLON) {
        cc_expr expr = {0};
        cc_report (reader, CC_DL_WARNING, "extra ';' outside of a function is not allowed");
        cc_consume_token (reader);
        return expr;
    }
#endif

    return cc_parse_declaration_or_fndef (reader, 1);
}

/**
 * @brief Walk the entire AST and compute the full C type of every expression.
 *        After this pass the code generator can simply read expr->resolved_type
 *        instead of calling cc_get_expr_type.
 */
static void cc_annotate_types(cc_reader *reader, cc_expr *expr)
{
    size_t i;
    cc_type t = {CC_TREE_TYPE};  /* start with clean int */

    if (expr == NULL) return;

    switch (expr->type) {
    case CC_EXPR_NONE:
        break;

    case CC_EXPR_CONSTANT:
        t.mode = CC_TYPE_INT;
        break;

    case CC_EXPR_STRING:
        t.mode = CC_TYPE_CHAR;
        t.ptr_depth = 1;
        break;

    case CC_EXPR_VARREF:
    {
        cc_tree tree = expr->data.var_ref.var;
        if (TREE_TYPE(tree) == CC_TREE_VAR) {
            cc_variable *var = (cc_variable *)tree;
            t = var->type;
        } else if (TREE_TYPE(tree) == CC_TREE_PARAM) {
            cc_param *param = (cc_param *)tree;
            t = param->type;
        }
        break;
    }

    case CC_EXPR_SUBSCRIPT:
    {
        cc_expr *base = expr->data.binary_op.left;
        cc_expr *index = expr->data.binary_op.right;
        cc_annotate_types(reader, base);
        cc_annotate_types(reader, index);

        if (base->resolved_type.ptr_depth > 0) {
            t = base->resolved_type;
            t.ptr_depth--;
        } else if (base->resolved_type.array_size > 0) {
            t = base->resolved_type;
            t.array_size = 0;
        } else {
            t.mode = CC_TYPE_INT;
        }
        break;
    }

    case CC_EXPR_DEREF:
    {
        cc_expr *operand = expr->data.unary_op.expr;
        cc_annotate_types(reader, operand);
        if (operand->resolved_type.ptr_depth > 0) {
            t = operand->resolved_type;
            t.ptr_depth--;
        } else {
            t.mode = CC_TYPE_INT;
        }
        break;
    }

    case CC_EXPR_ADDRESSOF:
    {
        cc_expr *operand = expr->data.addr_of.operand;
        cc_annotate_types(reader, operand);
        t = operand->resolved_type;
        t.ptr_depth++;
        break;
    }

    case CC_EXPR_CAST:
    {
        cc_expr *inner = expr->data.cast.expr;
        cc_annotate_types(reader, inner);
        t = expr->data.cast.type;
        break;
    }

    case CC_EXPR_CALL:
    {
        for (i = 0; i < expr->data.call.n_params; i++)
            cc_annotate_types(reader, &expr->data.call.params[i]);

        if (expr->data.call.callee_func) {
            cc_variable *func = expr->data.call.callee_func;
            if (func->type.mode == CC_TYPE_FUNCTION)
                t = *func->type.data.f.return_type;
            else
                t.mode = CC_TYPE_INT;
        } else {
            t.mode = CC_TYPE_INT;
        }
        break;
    }

    case CC_EXPR_PLUS:
    case CC_EXPR_MINUS:
    case CC_EXPR_MUL:
    case CC_EXPR_DIV:
    case CC_EXPR_REM:
    case CC_EXPR_BIT_AND:
    case CC_EXPR_BIT_OR:
    case CC_EXPR_BIT_XOR:
    case CC_EXPR_LSHIFT:
    case CC_EXPR_RSHIFT:
    case CC_EXPR_LT:
    case CC_EXPR_LTE:
    case CC_EXPR_GT:
    case CC_EXPR_GTE:
    case CC_EXPR_EQ:
    case CC_EXPR_NEQ:
    case CC_EXPR_AND:
    case CC_EXPR_OR:
    {
        cc_expr *left  = expr->data.binary_op.left;
        cc_expr *right = expr->data.binary_op.right;
        cc_annotate_types(reader, left);
        cc_annotate_types(reader, right);

        if (expr->type == CC_EXPR_PLUS || expr->type == CC_EXPR_MINUS) {
            if (left->resolved_type.ptr_depth > 0 && right->resolved_type.ptr_depth == 0)
                t = left->resolved_type;
            else if (left->resolved_type.ptr_depth == 0 && right->resolved_type.ptr_depth > 0) {
                if (expr->type == CC_EXPR_PLUS)
                    t = right->resolved_type;
                else
                    t.mode = CC_TYPE_INT;
            } else if (left->resolved_type.ptr_depth > 0 && right->resolved_type.ptr_depth > 0
                       && expr->type == CC_EXPR_MINUS) {
                t.mode = CC_TYPE_INT;
            } else {
                t.mode = CC_TYPE_INT;
            }
        } else if (expr->type == CC_EXPR_LT  || expr->type == CC_EXPR_LTE ||
                   expr->type == CC_EXPR_GT  || expr->type == CC_EXPR_GTE ||
                   expr->type == CC_EXPR_EQ  || expr->type == CC_EXPR_NEQ ||
                   expr->type == CC_EXPR_AND || expr->type == CC_EXPR_OR) {
            t.mode = CC_TYPE_INT;
        } else {
            t.mode = CC_TYPE_INT;
        }
        break;
    }

    case CC_EXPR_POSTINC:
    case CC_EXPR_POSTDEC:
    {
        cc_expr *sub = expr->data.unary_op.expr;
        cc_annotate_types(reader, sub);
        t.mode = CC_TYPE_INT;
        break;
    }

    case CC_EXPR_ASSIGN:
    {
        cc_expr *lhs = expr->data.binary_op.left;
        cc_expr *rhs = expr->data.binary_op.right;
        cc_annotate_types(reader, lhs);
        cc_annotate_types(reader, rhs);
        t = lhs->resolved_type;
        break;
    }

    case CC_EXPR_ASSIGN_OP:
    {
        cc_expr *lhs = expr->data.assign_op.left;
        cc_expr *rhs = expr->data.assign_op.right;
        cc_annotate_types(reader, lhs);
        cc_annotate_types(reader, rhs);
        t = lhs->resolved_type;
        break;
    }

    case CC_EXPR_TERNARY:
    {
        cc_annotate_types(reader, expr->data.ternary.cond_expr);
        cc_annotate_types(reader, expr->data.ternary.true_expr);
        cc_annotate_types(reader, expr->data.ternary.false_expr);
        t = expr->data.ternary.true_expr->resolved_type;
        break;
    }

    case CC_EXPR_SIZEOF:
        t.mode = CC_TYPE_INT;
        break;

    case CC_EXPR_BLOCK:
        for (i = 0; i < expr->data.block.n_exprs; i++)
            cc_annotate_types(reader, &expr->data.block.exprs[i]);
        break;

    case CC_EXPR_DECL:
        break;

    case CC_EXPR_IF:
        cc_annotate_types(reader, expr->data.if_else.cond_expr);
        cc_annotate_types(reader, expr->data.if_else.body_expr);
        if (expr->data.if_else.else_expr)
            cc_annotate_types(reader, expr->data.if_else.else_expr);
        break;

    case CC_EXPR_WHILE:
    case CC_EXPR_DO:
        cc_annotate_types(reader, expr->data.if_else.cond_expr);
        cc_annotate_types(reader, expr->data.if_else.body_expr);
        break;

    case CC_EXPR_FOR:
        cc_annotate_types(reader, expr->data.for_loop.init_expr);
        cc_annotate_types(reader, expr->data.for_loop.cond_expr);
        cc_annotate_types(reader, expr->data.for_loop.body_expr);
        cc_annotate_types(reader, expr->data.for_loop.post_expr);
        break;

    case CC_EXPR_RETURN:
        if (expr->data.ret.ret_expr)
            cc_annotate_types(reader, expr->data.ret.ret_expr);
        break;

    case CC_EXPR_BREAK:
        break;

    default:
        printf("cc_annotate_types: unhandled expression type %u\n", expr->type);
        abort();
    }

    expr->resolved_type = t;   /* store the resolved type */
}

/**
 * @brief Perform the parsing until EOF is reached
 * @param reader 
 */
static void cc_parser_do(cc_reader *reader)
{
    cc_expr *expr;
    expr = reader->root_expr = xcalloc (1, sizeof(cc_expr));
    expr->id = cc_get_unique_id(reader);
    expr->type = CC_EXPR_BLOCK;
    reader->curr_block = expr;
    enter_scope ();
    while (reader->curr_token->type != CC_TOKEN_EOF)
    {
        expr->data.block.exprs = xrealloc(expr->data.block.exprs,
                                          (expr->data.block.n_exprs + 1)
                                          * sizeof(cc_expr));
        expr->data.block.exprs[expr->data.block.n_exprs++]
            = cc_parse_external_declaration (reader);
    }

    /* TODO: constant propagation, operator precedence,
     * elimination offsets, packing, string-optimizations (such as using
     * the stack for small strings), pattern matching, behaviour detection
     * etc, etc, etc */
#ifdef DEBUG
    cc_dump_expr(reader, reader->root_expr);
#endif
    exit_scope ();

    /* Annotate the entire AST with resolved types */
    cc_annotate_types(reader, reader->root_expr);
}

int cc_parse_file(cc_reader *reader)
{
    if (reader->input == NULL) {
        cc_lex_with_preprocess (reader);
    } else {
        char line[80];
        
        while (fgets(line, sizeof(line), reader->input) != 0)
            cc_lex_line(reader, line);
    }
#ifdef DEBUG
    cc_dump_tokens(reader);
#endif

    if (reader->tokens == NULL)
    {
        cc_report(reader, CC_DL_WARNING, "No code to parse");
        return 0;
    }

    /* Add EOF token */
    reader->tokens = xrealloc(reader->tokens, (reader->n_tokens + 1)
                                              * sizeof(cc_token));
    reader->tokens[reader->n_tokens++].type = CC_TOKEN_EOF;
    reader->curr_token = &reader->tokens[0];

    cc_parser_do (reader);
    cc_codegen (reader, reader->root_expr);
#ifdef DEBUG
    printf("+++End of compilation\n");
#endif
    return 0;
}
