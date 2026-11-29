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
#include "support.h"
#include "xmalloc.h"

#define NUM_REGS 9
typedef enum cc_reg_type {
    CC_REGTYPE_XL_XH, /* Has XL/XH counterparts */
    CC_REGTYPE_SP, /* Stack pointer */
    CC_REGTYPE_FP /* Frame pointer */
} cc_reg_type;

struct cc_reg_info {
    const char *name;
    char in_use;
    cc_reg_type type;
};

struct cc_reg_info regs[NUM_REGS] = {
    { "eax", 0, CC_REGTYPE_XL_XH },
    { "ebx", 0, CC_REGTYPE_XL_XH },
    { "ecx", 0, CC_REGTYPE_XL_XH },
    { "edx", 0, CC_REGTYPE_XL_XH },
    { "esi", 0, CC_REGTYPE_XL_XH },
    { "edi", 0, CC_REGTYPE_XL_XH },
    { "ebp", 0, CC_REGTYPE_XL_XH },
    { "esp", 0, CC_REGTYPE_XL_XH },
    { NULL,  0, 0 }
};

static size_t stack_size;

static size_t cc_i386gen_push(cc_reader *reader, const cc_expr *expr);
static void cc_i386gen_prologue(cc_reader *reader, const cc_expr *expr);
static void cc_i386gen_epilogue(cc_reader *reader, const cc_expr *expr);
static void cc_i386gen_runtime_funptr(cc_reader *reader, const cc_expr *expr);
static void cc_i386gen_return(cc_reader *reader, const cc_expr *expr);
static void cc_i386gen_top(cc_reader *reader, const cc_expr *expr);
void cc_codegen(cc_reader *reader, const cc_expr *expr);

/**
 * @brief Push an expression into the stack
 * 
 * @param reader Reader object
 * @param expr Expression to push into the stack
 * @return size_t Pushed bytes
 */
static size_t cc_i386gen_push(cc_reader *reader, const cc_expr *expr)
{
    size_t i, len;
    switch (expr->type)
    {
    case CC_EXPR_NONE:
        fprintf(reader->output, ";; none");
        break;
    case CC_EXPR_STRING:
        fprintf(reader->output, "\tpushl $S%u\n", expr->id);
        fprintf(reader->output, "\tjmp S%u_end\n", expr->id);
        fprintf(reader->output, "S%u:\n", expr->id);
        len = strlen(expr->data.string.data);
        for (i = 0; i < len; i++)
            fprintf(reader->output, ".byte 0x%x\n", expr->data.string.data[i]);
        fprintf(reader->output, ".byte 0x%x\n", expr->data.string.data[i]);
        fprintf(reader->output, "\n");
        fprintf(reader->output, "S%u_end:\n", expr->id);
        return 4;
    case CC_EXPR_CONSTANT:
        fprintf(reader->output, "\tpushl $%lu\n", expr->data._const.numval);
        return 4;
    case CC_EXPR_VARREF:
        {
            cc_variable *var = expr->data.var_ref.var;

            if (TREE_TYPE (expr->data.var_ref.var) != CC_TREE_VAR) {
                printf("Unknown1 varref tree type %u\n", TREE_TYPE (expr->data.var_ref.var));
                abort();
            }
            
            if (var->linkage == CC_LINKAGE_AUTO)
            {
                size_t size;
                size = cc_get_variable_size(reader, var) / 8;
                fprintf(reader->output, "\tpushl -%d(%%ebp)\n",
                        reader->curr_block->data.block.stack_depth
                        + var->block_offset
                        + size);
            }
            else
            {
                fprintf(reader->output, "\tpushl _%s\n", var->name);
            }
            return 4;
        }
    case CC_EXPR_ADDRESSOF:
        {
            cc_variable *var = expr->data.var_ref.var;

            if (TREE_TYPE (expr->data.var_ref.var) != CC_TREE_VAR) {
                printf("Unknown2 varref tree type %u\n", TREE_TYPE (expr->data.var_ref.var));
                abort();
            }

            if ((var->type.mode != CC_TYPE_FUNCTION)
                && (var->linkage == CC_LINKAGE_AUTO))
            {
                size_t size;
                size = cc_get_variable_size(reader, var) / 8;
                fprintf(reader->output, "\tleal -%d(%%ebp), %%eax\n"
                                        "\tpushl %%eax\n",
                        reader->curr_block->data.block.stack_depth
                        + var->block_offset
                        + size);
            }
            else
            {
                fprintf(reader->output, "\tpushl $_%s\n", var->name);
            }
            return 4;
        }
    default:
        printf("Unknown3 expr type %u for prologue\n", expr->type);
        abort();
    }
    return 0;
}

static void cc_i386gen_prologue(cc_reader *reader, const cc_expr *expr)
{
    fprintf(reader->output, "\tpushl %%ebp\n");
    fprintf(reader->output, "\tmovl %%esp, %%ebp\n");
    stack_size = 0;
}

static void cc_i386gen_epilogue(cc_reader *reader, const cc_expr *expr)
{
    if (expr == NULL)
    {
        fprintf(reader->output, "\tretl\n");
        return;
    }

    if (expr->type == CC_EXPR_BLOCK)
    {
        fprintf(reader->output, "\tmovl %%ebp, %%esp\n");
        fprintf(reader->output, "\tpopl %%ebp\n");
        fprintf(reader->output, "\tretl\n");
        return;
    }
    printf("Unknown4 expr type %u for epilogue\n", expr->type);
    abort();
}

/**
 * @brief Handle function pointers computed at runtime
 * 
 * @param reader Reader object
 * @param expr Expression containing the expressions to be computed AT runtime
 */
static void cc_i386gen_runtime_funptr(cc_reader *reader, const cc_expr *expr)
{
    printf("Dynamic call for runtime not implemented yet\n");
    abort();
}

/**
 * @brief Generate return instructions for i386
 * 
 * @param reader Reader object
 * @param expr Expression **of** the return, eg: expr->data.ret.ret_expr
 */
static void cc_i386gen_return(cc_reader *reader, const cc_expr *expr)
{
    if (expr != NULL)
        cc_i386gen_top(reader, expr);

    /* Emit the function epilogue directly so we actually return. */
    fprintf(reader->output, "\tmovl %%ebp, %%esp\n");
    fprintf(reader->output, "\tpopl %%ebp\n");
    fprintf(reader->output, "\tretl\n");
}

static void cc_i386gen_decl(cc_reader *reader, cc_variable *var)
{
    size_t size = cc_get_variable_size(reader, var);

    size /= 8; /* variable size given in bits - convert to bytes */

    /*
     * Increment the global stack_size first,
     * then assign that value to the variable's offset.
     */
    stack_size += size;
    var->block_offset = stack_size;

    fprintf(reader->output, "\tsubl $%u, %%esp #_%s, %u\n", size, var->name,
            (unsigned int)var->block_offset);

    /* If an initializer is present, generate code to evaluate it and
     * store the value into the variable's stack location. */
    if (var->init_expr != NULL) {
        cc_i386gen_top(reader, var->init_expr);   /* result now in %eax */
        fprintf(reader->output, "\tmovl %%eax, -%lu(%%ebp)  # init %s\n",
                (unsigned long)var->block_offset, var->name);
    }
}

static void cc_i386gen_cond_jump(cc_reader *reader,
                                 const cc_expr *cond_expr,
                                 const char *false_label)
{
    if (cond_expr->type == CC_EXPR_LT  ||
        cond_expr->type == CC_EXPR_LTE ||
        cond_expr->type == CC_EXPR_GT  ||
        cond_expr->type == CC_EXPR_GTE ||
        cond_expr->type == CC_EXPR_EQ  ||
        cond_expr->type == CC_EXPR_NEQ)
    {
        cc_i386gen_top(reader, cond_expr->data.binary_op.left);
        fprintf(reader->output, "\tpushl %%eax\n");
        cc_i386gen_top(reader, cond_expr->data.binary_op.right);
        fprintf(reader->output, "\tmovl %%eax, %%ecx\n");
        fprintf(reader->output, "\tpopl %%eax\n");
        fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
        switch (cond_expr->type) {
            case CC_EXPR_LT:
                fprintf(reader->output, "\tjnl %s\n", false_label);
                break;
            case CC_EXPR_LTE:
                fprintf(reader->output, "\tjnle %s\n", false_label);
                break;
            case CC_EXPR_GT:
                fprintf(reader->output, "\tjng %s\n", false_label);
                break;
            case CC_EXPR_GTE:
                fprintf(reader->output, "\tjnge %s\n", false_label);
                break;
            case CC_EXPR_EQ:
                fprintf(reader->output, "\tjne %s\n", false_label);
                break;
            case CC_EXPR_NEQ:
                fprintf(reader->output, "\tje %s\n", false_label);
                break;
            default:
                break;
        }
    }
    else
    {
        cc_i386gen_top(reader, cond_expr);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjz %s\n", false_label);
    }
}

static void cc_i386gen_if(cc_reader *reader, const cc_expr *if_expr)
{
    const cc_expr *cond = if_expr->data.if_else.cond_expr;
    const cc_expr *body = if_expr->data.if_else.body_expr;
    const cc_expr *else_body = if_expr->data.if_else.else_expr;

    char else_label[32];
    char end_label[32];

    if (else_body != NULL) {
        sprintf(else_label, "L%lu_else", (unsigned long)if_expr->id);
        sprintf(end_label,  "L%lu_end",  (unsigned long)if_expr->id);

        /* if condition is false, jump to else_label */
        cc_i386gen_cond_jump(reader, cond, else_label);

        /* true body */
        cc_i386gen_top(reader, body);
        /* skip the else branch */
        fprintf(reader->output, "\tjmp %s\n", end_label);

        /* else branch */
        fprintf(reader->output, "%s:\n", else_label);
        cc_i386gen_top(reader, else_body);

        fprintf(reader->output, "%s:\n", end_label);
    } else {
        /* simple if without else */
        sprintf(end_label, "L%lu_end", (unsigned long)if_expr->id);
        cc_i386gen_cond_jump(reader, cond, end_label);
        cc_i386gen_top(reader, body);
        fprintf(reader->output, "%s:\n", end_label);
    }
}

static void cc_i386gen_while(cc_reader *reader, const cc_expr *cond_expr,
                             const cc_expr *body_expr)
{
    char loop_label[32];
    char end_label[32];
    sprintf(loop_label, "L%lu_loop", (unsigned long)body_expr->id);
    sprintf(end_label,  "L%lu_end",  (unsigned long)body_expr->id);
    fprintf(reader->output, "%s:\n", loop_label);
    cc_i386gen_cond_jump(reader, cond_expr, end_label);
    cc_i386gen_top(reader, body_expr);
    fprintf(reader->output, "\tjmp %s\n", loop_label);
    fprintf(reader->output, "%s:\n", end_label);
}

static void cc_i386gen_do(cc_reader *reader, const cc_expr *cond_expr,
                          const cc_expr *body_expr)
{
    char loop_label[32];
    char end_label[32];
    sprintf(loop_label, "L%lu_loop", (unsigned long)body_expr->id);
    sprintf(end_label,  "L%lu_end",  (unsigned long)body_expr->id);
    fprintf(reader->output, "%s:\n", loop_label);
    cc_i386gen_top(reader, body_expr);
    if (cond_expr->type == CC_EXPR_LT  ||
        cond_expr->type == CC_EXPR_LTE ||
        cond_expr->type == CC_EXPR_GT  ||
        cond_expr->type == CC_EXPR_GTE ||
        cond_expr->type == CC_EXPR_EQ  ||
        cond_expr->type == CC_EXPR_NEQ)
    {
        cc_i386gen_top(reader, cond_expr->data.binary_op.left);
        fprintf(reader->output, "\tpushl %%eax\n");
        cc_i386gen_top(reader, cond_expr->data.binary_op.right);
        fprintf(reader->output, "\tmovl %%eax, %%ecx\n");
        fprintf(reader->output, "\tpopl %%eax\n");
        fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
        switch (cond_expr->type) {
            case CC_EXPR_LT:
                fprintf(reader->output, "\tjl %s\n", loop_label);
                break;
            case CC_EXPR_LTE:
                fprintf(reader->output, "\tjle %s\n", loop_label);
                break;
            case CC_EXPR_GT:
                fprintf(reader->output, "\tjg %s\n", loop_label);
                break;
            case CC_EXPR_GTE:
                fprintf(reader->output, "\tjge %s\n", loop_label);
                break;
            case CC_EXPR_EQ:
                fprintf(reader->output, "\tje %s\n", loop_label);
                break;
            case CC_EXPR_NEQ:
                fprintf(reader->output, "\tjne %s\n", loop_label);
                break;
            default:
                break;
        }
    }
    else
    {
        cc_i386gen_top(reader, cond_expr);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjnz %s\n", loop_label);
    }
    fprintf(reader->output, "%s:\n", end_label);
}

static void cc_i386gen_for(cc_reader *reader, const cc_expr *expr)
{
    char loop_label[32];
    char end_label[32];
    sprintf(loop_label, "L%lu_loop", (unsigned long)expr->id);
    sprintf(end_label,  "L%lu_end",  (unsigned long)expr->id);
    if (expr->data.for_loop.init_expr->type != CC_EXPR_NONE)
        cc_i386gen_top(reader, expr->data.for_loop.init_expr);
    fprintf(reader->output, "%s:\n", loop_label);
    if (expr->data.for_loop.cond_expr->type != CC_EXPR_NONE)
        cc_i386gen_cond_jump(reader, expr->data.for_loop.cond_expr, end_label);
    cc_i386gen_top(reader, expr->data.for_loop.body_expr);
    if (expr->data.for_loop.post_expr->type != CC_EXPR_NONE)
        cc_i386gen_top(reader, expr->data.for_loop.post_expr);
    fprintf(reader->output, "\tjmp %s\n", loop_label);
    fprintf(reader->output, "%s:\n", end_label);
}

static void cc_i386gen_binary_op (cc_reader *reader, const cc_expr *expr)
{
    /* Handle logical && and || with short-circuit evaluation */
    if (expr->type == CC_EXPR_AND) {
        char false_label[32], end_label[32];
        sprintf(false_label, "L%lu_false", (unsigned long)expr->id);
        sprintf(end_label,  "L%lu_end",   (unsigned long)expr->id);

        /* Evaluate left side */
        cc_i386gen_top(reader, expr->data.binary_op.left);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjz %s\n", false_label);

        /* Evaluate right side */
        cc_i386gen_top(reader, expr->data.binary_op.right);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjz %s\n", false_label);

        /* Both true */
        fprintf(reader->output, "\tmovl $1, %%eax\n");
        fprintf(reader->output, "\tjmp %s\n", end_label);

        /* False branch */
        fprintf(reader->output, "%s:\n", false_label);
        fprintf(reader->output, "\tmovl $0, %%eax\n");

        fprintf(reader->output, "%s:\n", end_label);
        return;
    }

    if (expr->type == CC_EXPR_OR) {
        char true_label[32], end_label[32];
        sprintf(true_label, "L%lu_true", (unsigned long)expr->id);
        sprintf(end_label,  "L%lu_end",  (unsigned long)expr->id);

        /* Evaluate left side */
        cc_i386gen_top(reader, expr->data.binary_op.left);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjnz %s\n", true_label);

        /* Evaluate right side */
        cc_i386gen_top(reader, expr->data.binary_op.right);
        fprintf(reader->output, "\ttestl %%eax, %%eax\n");
        fprintf(reader->output, "\tjnz %s\n", true_label);

        /* Both false */
        fprintf(reader->output, "\tmovl $0, %%eax\n");
        fprintf(reader->output, "\tjmp %s\n", end_label);

        /* True branch */
        fprintf(reader->output, "%s:\n", true_label);
        fprintf(reader->output, "\tmovl $1, %%eax\n");

        fprintf(reader->output, "%s:\n", end_label);
        return;
    }

    /* For all other binary operators, use the original push/pop method */
    cc_i386gen_top(reader, expr->data.binary_op.left);
    fprintf(reader->output, "\tpushl %%eax\n");

    cc_i386gen_top(reader, expr->data.binary_op.right);
    fprintf(reader->output, "\tmovl %%eax, %%ecx\n");

    fprintf(reader->output, "\tpopl %%eax\n");

    /* Scale integer operand for pointer arithmetic (only for + and -) */
    if (expr->type == CC_EXPR_PLUS || expr->type == CC_EXPR_MINUS)
    {
        cc_type t = expr->resolved_type;                           /* <-- now from annotation */
        cc_type left_type  = expr->data.binary_op.left->resolved_type;
        cc_type right_type = expr->data.binary_op.right->resolved_type;

        if (left_type.ptr_depth > 0 && right_type.ptr_depth == 0)
        {
            cc_type pointee = t;
            size_t scale;
            /* pointer + int, or pointer - int: scale right (in %ecx) */
            pointee.ptr_depth--;
            scale = cc_get_type_size(reader, &pointee) / 8;
            if (scale > 1) {
                fprintf(reader->output, "\timull $%u, %%ecx\n", (unsigned)scale);
            }
        }
        else if (left_type.ptr_depth == 0 && right_type.ptr_depth > 0)
        {
            cc_type pointee = t;
            size_t scale;
            /* int + pointer: scale left (in %eax) */
            pointee.ptr_depth--;
            scale = cc_get_type_size(reader, &pointee) / 8;
            if (scale > 1) {
                fprintf(reader->output, "\tpushl %%ecx\n");
                fprintf(reader->output, "\timull $%u, %%eax\n", (unsigned)scale);
                fprintf(reader->output, "\tpopl %%ecx\n");
            }
        }
        else if (left_type.ptr_depth > 0 && right_type.ptr_depth > 0)
        {
            if (expr->type == CC_EXPR_MINUS) {
                cc_type pointee_type = left_type;
                size_t scale;
                /* pointer - pointer: compute difference in bytes, then divide by element size */
                fprintf(reader->output, "\tsubl %%ecx, %%eax\n");
                pointee_type.ptr_depth--;
                scale = cc_get_type_size(reader, &pointee_type) / 8;
                if (scale > 1) {
                    fprintf(reader->output, "\tmovl $%u, %%ecx\n", (unsigned)scale);
                    fprintf(reader->output, "\tcltd\n");
                    fprintf(reader->output, "\tidivl %%ecx\n");
                }
                return; /* skip the normal switch */
            } else {
                /* pointer + pointer: invalid, fall through to generic addl */
            }
        }
    }

    switch (expr->type) {
        case CC_EXPR_MUL:
            fprintf(reader->output, "\timull %%ecx, %%eax\n");
            break;
        case CC_EXPR_PLUS:
            fprintf(reader->output, "\taddl %%ecx, %%eax\n");
            break;
        case CC_EXPR_MINUS:
            fprintf(reader->output, "\tsubl %%ecx, %%eax\n");
            break;
        case CC_EXPR_LSHIFT:
            fprintf(reader->output, "\tshll %%cl, %%eax\n");
            break;
        case CC_EXPR_RSHIFT:
            fprintf(reader->output, "\tsarl %%cl, %%eax\n");
            break;
        case CC_EXPR_LT:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsetl %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_LTE:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsetle %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_GT:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsetg %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_GTE:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsetge %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_EQ:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsete %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_NEQ:
            fprintf(reader->output, "\tcmpl %%ecx, %%eax\n");
            fprintf(reader->output, "\tsetne %%al\n");
            fprintf(reader->output, "\tmovzbl %%al, %%eax\n");
            break;
        case CC_EXPR_BIT_AND:
            fprintf(reader->output, "\tandl %%ecx, %%eax\n");
            break;
        case CC_EXPR_BIT_OR:
            fprintf(reader->output, "\torl %%ecx, %%eax\n");
            break;
        case CC_EXPR_BIT_XOR:
            fprintf(reader->output, "\txorl %%ecx, %%eax\n");
            break;
        case CC_EXPR_DIV:
            fprintf(reader->output, "\tcltd\n");
            fprintf(reader->output, "\tidivl %%ecx\n");
            break;
        case CC_EXPR_REM:
            fprintf(reader->output, "\tcltd\n");
            fprintf(reader->output, "\tidivl %%ecx\n");
            fprintf(reader->output, "\tmovl %%edx, %%eax\n");
            break;
        default:
            printf("unknown7 expr %u\n", expr->type);
            abort();
    }
}

/**
 * @brief Recursively compute the effective address of a subscript expression.
 *
 * On return %eax holds the address of the element.
 * *element_size is set to the size in bytes of that element.
 *
 * The caller must ensure that any value currently in %eax is saved
 * before calling this function, as %eax will be clobbered.
 *
 * @param is_top  1 if this is the outermost call (the caller will load the
 *                final value from (%eax)); 0 if the result will be used as a
 *                base for another subscript.
 */
static void cc_i386gen_subscript_addr(cc_reader *reader,
                                      const cc_expr *base,
                                      size_t *element_size,
                                      int is_top)
{
    if (base->type == CC_EXPR_VARREF) {
        cc_tree tree = base->data.var_ref.var;
        cc_type ty = base->resolved_type;      /* <-- now from annotation */

        if (TREE_TYPE(tree) == CC_TREE_PARAM) {
            cc_param *param = (cc_param *)tree;
            /* Parameters hold the pointer value directly on the stack */
            fprintf(reader->output, "\tmovl %d(%%ebp), %%eax  # param %s\n",
                    8 + param->index * 4, param->name);
            /* After this, %eax holds the pointer value itself */
            /* Compute element size from the pointed-to type */
            if (ty.ptr_depth > 0) {
                cc_type pointee = ty;
                pointee.ptr_depth--;
                *element_size = cc_get_type_size(reader, &pointee) / 8;
            } else {
                *element_size = 4; /* fallback */
            }
            return;
        }

        if (TREE_TYPE(tree) == CC_TREE_VAR) {
            cc_variable *var = (cc_variable *)tree;

            /* Handle a pointer variable (imported or local) */
            if (ty.ptr_depth > 0) {
                cc_type pointee = ty;
                /* Load the pointer value from its storage */
                if (var->linkage == CC_LINKAGE_AUTO) {
                    fprintf(reader->output, "\tmovl -%u(%%ebp), %%eax  # load ptr %s\n",
                            var->block_offset, var->name);
                } else {
                    fprintf(reader->output, "\tmovl _%s, %%eax  # load ptr %s\n",
                            var->name, var->name);
                }
                pointee.ptr_depth--;
                *element_size = cc_get_type_size(reader, &pointee) / 8;
                return;
            }

            /* Array variable */
            if (ty.array_size > 0) {
                size_t total = cc_get_variable_size(reader, var) / 8;
                *element_size = total / ty.array_size;
            } else {
                /* Incomplete array (e.g. extern without bounds).
                   Compute the size of a single element. */
                cc_type elem_type = ty;
                elem_type.array_size = 1;
                *element_size = cc_get_type_size(reader, &elem_type) / 8;
            }

            if (var->linkage == CC_LINKAGE_AUTO) {
                fprintf(reader->output, "\tleal -%u(%%ebp), %%eax  # base of %s\n",
                        var->block_offset, var->name);
            } else {
                fprintf(reader->output, "\tmovl $_%s, %%eax  # base of %s\n",
                        var->name, var->name);
            }
            return;
        }

        printf("Subscript base VARREF has unknown tree type\n");
        abort();
    }

    if (base->type == CC_EXPR_SUBSCRIPT) {
        cc_expr *inner_base = base->data.binary_op.left;
        cc_expr *index_expr = base->data.binary_op.right;
        size_t inner_elem_size;
        cc_type inner_type = inner_base->resolved_type;     /* <-- now from annotation */

        /* Step 1: evaluate the index and save it */
        cc_i386gen_top(reader, index_expr);
        fprintf(reader->output, "\tpushl %%eax  # save index\n");

        /* Step 2: compute the address of the inner base */
        cc_i386gen_subscript_addr(reader, inner_base, &inner_elem_size, 0);

        /* After the recursive call, %eax holds either:
         *   - the address of an array (if inner_base was an array)
         *   - the loaded pointer value (if inner_base was a pointer)
         */

        /* Step 3: compute the address of the element we want */
        fprintf(reader->output, "\tpopl %%ecx  # restore index\n");

        /* Use a scaled lea if the size is 1,2,4,8; otherwise multiply and add */
        if (inner_elem_size == 1 || inner_elem_size == 2 ||
            inner_elem_size == 4 || inner_elem_size == 8) {
            fprintf(reader->output, "\tleal (%%eax, %%ecx, %u), %%eax  # subscript\n",
                    (unsigned)inner_elem_size);
        } else {
            fprintf(reader->output, "\timull $%u, %%ecx\n", (unsigned)inner_elem_size);
            fprintf(reader->output, "\taddl %%ecx, %%eax\n");
        }

        /* Step 4: Determine the element size for the *next* subscript,
         * and if the current element is a pointer, load it if needed. */
        if (inner_type.ptr_depth > 0) {
            if (!is_top) {
                cc_type pointee_of_loaded = inner_type;
                /* Load the pointer value for the next dimension */
                fprintf(reader->output, "\tmovl (%%eax), %%eax  # load pointer for next dimension\n");
                /* The element selected by this subscript had type (inner_type with one
                 * pointer level removed).  After loading that pointer, the base for the
                 * next subscript is *its* pointee.  So we must drop two pointer levels
                 * total relative to inner_type. */
                pointee_of_loaded.ptr_depth -= 2;   /* char** -> char */
                *element_size = cc_get_type_size(reader, &pointee_of_loaded) / 8;
            } else {
                /* Topmost subscript: the caller will do a final load
                 * of the value. The size of that load is the pointee size. */
                cc_type pointee = inner_type;
                pointee.ptr_depth--;
                *element_size = cc_get_type_size(reader, &pointee) / 8;
            }
        } else if (inner_type.array_size > 0) {
            size_t total = cc_get_type_size(reader, &inner_type) / 8;
            *element_size = total / inner_type.array_size;
        } else {
            /* scalar element */
            *element_size = cc_get_type_size(reader, &inner_type) / 8;
        }

        return;
    }

    printf("Subscript base is not a variable or subscript\n");
    abort();
}

static void cc_i386gen_top(cc_reader *reader, const cc_expr *expr)
{
    size_t i;
    switch (expr->type)
    {
        case CC_EXPR_NONE:
            break;
        case CC_EXPR_MUL:
        case CC_EXPR_PLUS:
        case CC_EXPR_MINUS:
        case CC_EXPR_LSHIFT:
        case CC_EXPR_RSHIFT:
        case CC_EXPR_LT:
        case CC_EXPR_LTE:
        case CC_EXPR_GT:
        case CC_EXPR_GTE:
        case CC_EXPR_EQ:
        case CC_EXPR_NEQ:
        case CC_EXPR_BIT_AND:
        case CC_EXPR_BIT_OR:
        case CC_EXPR_BIT_XOR:
        case CC_EXPR_DIV:
        case CC_EXPR_REM:
        case CC_EXPR_AND:
        case CC_EXPR_OR:
            cc_i386gen_binary_op (reader, expr);
            break;
        case CC_EXPR_DECL:
            cc_i386gen_decl (reader, expr->data.decl.var);
            break;
        case CC_EXPR_IF:
            cc_i386gen_if(reader, expr);
            break;
        case CC_EXPR_WHILE:
            cc_i386gen_while(reader, expr->data.if_else.cond_expr,
                             expr->data.if_else.body_expr);
            break;
        case CC_EXPR_DO:
            cc_i386gen_do(reader, expr->data.if_else.cond_expr,
                          expr->data.if_else.body_expr);
            break;
        case CC_EXPR_FOR:
            cc_i386gen_for(reader, expr);
            break;
        case CC_EXPR_RETURN:
            cc_i386gen_return(reader, expr->data.ret.ret_expr);
            break;
        case CC_EXPR_BREAK:
            fprintf(reader->output, "\tjmp %s\n", expr->data.break_label);
            break;
        case CC_EXPR_ADDRESSOF:
            /* Evaluate address of variable or array element into %eax */
            {
                cc_expr *operand = expr->data.addr_of.operand;
                if (operand->type == CC_EXPR_VARREF) {
                    cc_variable *var = (cc_variable *)operand->data.var_ref.var;
                    if (TREE_TYPE(var) != CC_TREE_VAR) {
                        printf("ADDRESSOF requires a variable reference\n");
                        abort();
                    }
                    if (var->linkage == CC_LINKAGE_AUTO) {
                        fprintf(reader->output, "\tleal -%d(%%ebp), %%eax  # &%s\n",
                                var->block_offset, var->name);
                    } else {
                        fprintf(reader->output, "\tmovl $_%s, %%eax  # &%s\n",
                                var->name, var->name);
                    }
                } else if (operand->type == CC_EXPR_SUBSCRIPT) {
                    size_t elem_size;
                    cc_i386gen_subscript_addr(reader, operand, &elem_size, 1);
                    /* Address is now in %eax */
                } else {
                    printf("ADDRESSOF: operand type %u not supported\n", operand->type);
                    abort();
                }
            }
            break;
        case CC_EXPR_DEREF:
            /* Evaluate the pointer expression; result in %eax is the address. */
            cc_i386gen_top(reader, expr->data.unary_op.expr);
            /* Load the value at that address.  For now we always load 32 bits. */
            fprintf(reader->output, "\tmovl (%%eax), %%eax\n");
            break;
        case CC_EXPR_CAST:
            /* For now, casts are no-ops (all values are in %eax as ints).
             * Just evaluate the inner expression. */
            cc_i386gen_top(reader, expr->data.cast.expr);
            break;
        case CC_EXPR_SUBSCRIPT:
            /* Load the value of array[index] into %eax, using the
             * correct size so we don't load garbage from adjacent memory. */
            {
                size_t elem_size;
                cc_i386gen_subscript_addr(reader, expr, &elem_size, 1);

                if (elem_size == 1) {
                    fprintf(reader->output, "\tmovzbl (%%eax), %%eax  # load byte\n");
                } else if (elem_size == 2) {
                    fprintf(reader->output, "\tmovzwl (%%eax), %%eax  # load word\n");
                } else {
                    fprintf(reader->output, "\tmovl (%%eax), %%eax  # load dword\n");
                }
            }
            break;
        case CC_EXPR_CALL:
            stack_size = 0;
            /* Push arguments onto the stack, right to left */
            i = expr->data.call.n_params;
            while (i-- > 0)
            {
                const cc_expr *param_expr = &expr->data.call.params[i];
#if 0
                stack_size += cc_i386gen_push(reader, param_expr);
#else
                cc_i386gen_top (reader, param_expr);
                fprintf (reader->output, "\tpushl %%eax\n");
                stack_size += 4;
#endif
            }

            fprintf(reader->output, "\tcall ");
            if (expr->data.call.callee_func)
                fprintf(reader->output, "_%s\n", expr->data.call.callee_func->name);
            else if (expr->data.call.callee)
                cc_i386gen_runtime_funptr(reader, expr->data.call.callee);
            else
            {
                printf("No function on call expression???");
                abort();
            }

            /* Pop stack */
            fprintf(reader->output, "\taddl $%u, %%esp\n", stack_size);
            stack_size = 0;
            break;
        case CC_EXPR_STRING:
#if 0
            printf("str_%u: db ", expr->id);
            for (i = 0; i < strlen(expr->data.string.data); i++)
            {
                printf("0x%x", expr->data.string.data[i]);
                if (i < strlen(expr->data.string.data) - 1)
                    printf(", ");
            }
            printf("\n");
#endif
            fprintf(reader->output, "\tmovl $S%u, %%eax\n", expr->id);
            fprintf(reader->output, "\tjmp S%u_end\n", expr->id);
            fprintf(reader->output, "S%u:\n", expr->id);
            fprintf(reader->output, ".asciz \"%s\"\n", expr->data.string.data);
            fprintf(reader->output, "\n");
            fprintf(reader->output, "S%u_end:\n", expr->id);
            break;
        case CC_EXPR_CONSTANT:
#if 0
            printf("%lu", expr->data._const.numval);
#endif
            fprintf (reader->output, "\tmovl $%lu, %%eax\n", expr->data._const.numval);
            break;
        case CC_EXPR_BLOCK:
          {
            cc_expr *oldblock;
            oldblock = reader->curr_block;
            fprintf(reader->output, "# {\n");
            reader->curr_block = (cc_expr *)expr;
            for (i = 0; i < expr->data.block.n_exprs; i++)
                cc_i386gen_top(reader, &expr->data.block.exprs[i]);
            fprintf(reader->output, "# }\n");
            reader->curr_block = oldblock;
            break;
          }

        case CC_EXPR_ASSIGN:
            /* 1. Evaluate the right-hand side expression. Result ends up in %eax */
            cc_i386gen_top(reader, expr->data.binary_op.right);

            /* 2. Determine where to store %eax based on the left-hand side */
            if (expr->data.binary_op.left->type == CC_EXPR_VARREF)
            {
                cc_tree tree = expr->data.binary_op.left->data.var_ref.var;

                if (TREE_TYPE(tree) == CC_TREE_VAR)
                {
                    cc_variable *var = (cc_variable *)tree;

                    /* Local variable: move %eax to its stack offset */
                    fprintf(reader->output, "\tmovl %%eax, -%lu(%%ebp)\n",
                            (unsigned long)var->block_offset);
                }
                else if (TREE_TYPE(tree) == CC_TREE_PARAM)
                {
                    cc_param *param = (cc_param *)tree;
                    /* Parameter: move %eax to its positive stack offset (8, 12, etc) */
                    int offset = 8 + (param->index * 4);

                    fprintf(reader->output, "\tmovl %%eax, %d(%%ebp)\n", offset);
                }
            }
            else if (expr->data.binary_op.left->type == CC_EXPR_SUBSCRIPT)
            {
                /* Store to array[index] (handles nested subscripts) */
                cc_expr *lhs = expr->data.binary_op.left;
                size_t elem_size;

                /* Save the value to store (currently in %eax) */
                fprintf(reader->output, "\tpushl %%eax  # save value\n");

                /* Compute the effective address of the subscript expression */
                cc_i386gen_subscript_addr(reader, lhs, &elem_size, 1);

                /* Pop the saved value into %edx and store it */
                fprintf(reader->output, "\tpopl %%edx  # restore value\n");
                fprintf(reader->output, "\tmovl %%edx, (%%eax)  # store\n");
            }
            else
            {
                /* This handles cases where the left side isn't a simple variable */
                printf("Error: L-value required for assignment\n");
                abort();
            }
            break;

        case CC_EXPR_ASSIGN_OP:
            {
                cc_expr *lhs = expr->data.assign_op.left;
                cc_expr *rhs = expr->data.assign_op.right;
                cc_expr_type oper = expr->data.assign_op.oper;

                /* First, compute the address of the lvalue and keep it in %edx */
                if (lhs->type == CC_EXPR_VARREF) {
                    cc_tree tree = lhs->data.var_ref.var;
                    if (TREE_TYPE(tree) == CC_TREE_VAR) {
                        cc_variable *var = (cc_variable *)tree;
                        if (var->linkage == CC_LINKAGE_AUTO)
                            fprintf(reader->output, "\tleal -%lu(%%ebp), %%edx\n", (unsigned long)var->block_offset);
                        else
                            fprintf(reader->output, "\tmovl $_%s, %%edx\n", var->name);
                    } else if (TREE_TYPE(tree) == CC_TREE_PARAM) {
                        cc_param *param = (cc_param *)tree;
                        fprintf(reader->output, "\tleal %d(%%ebp), %%edx\n", 8 + param->index * 4);
                    }
                } else if (lhs->type == CC_EXPR_SUBSCRIPT) {
                    size_t elem_size;
                    /* compute address into %eax first, then move to %edx (subroutine uses %eax) */
                    cc_i386gen_subscript_addr(reader, lhs, &elem_size, 1);
                    fprintf(reader->output, "\tmovl %%eax, %%edx\n");
                } else {
                    printf("Compound assignment LHS not supported\n");
                    abort();
                }

                /* Load the current value from the address */
                fprintf(reader->output, "\tmovl (%%edx), %%eax\n");

                /* Evaluate RHS and apply the operation */
                cc_i386gen_top(reader, rhs);   /* result in %eax (RHS) */
                fprintf(reader->output, "\tmovl %%eax, %%ecx\n");   /* RHS in ecx */
                fprintf(reader->output, "\tmovl (%%edx), %%eax\n"); /* reload original value (in case RHS clobbered it) */

                /* Perform the binary operation on %eax (original) and %ecx (RHS) */
                switch (oper) {
                    case CC_EXPR_PLUS:   fprintf(reader->output, "\taddl %%ecx, %%eax\n"); break;
                    case CC_EXPR_MINUS:  fprintf(reader->output, "\tsubl %%ecx, %%eax\n"); break;
                    case CC_EXPR_MUL:    fprintf(reader->output, "\timull %%ecx, %%eax\n"); break;
                    case CC_EXPR_DIV:    fprintf(reader->output, "\tcltd\n\tidivl %%ecx\n"); break;
                    case CC_EXPR_REM:    fprintf(reader->output, "\tcltd\n\tidivl %%ecx\n\tmovl %%edx, %%eax\n"); break;
                    case CC_EXPR_LSHIFT: fprintf(reader->output, "\tshll %%cl, %%eax\n"); break;
                    case CC_EXPR_RSHIFT: fprintf(reader->output, "\tsarl %%cl, %%eax\n"); break;
                    case CC_EXPR_BIT_AND: fprintf(reader->output, "\tandl %%ecx, %%eax\n"); break;
                    case CC_EXPR_BIT_OR:  fprintf(reader->output, "\torl %%ecx, %%eax\n"); break;
                    case CC_EXPR_BIT_XOR: fprintf(reader->output, "\txorl %%ecx, %%eax\n"); break;
                    default: printf("Unknown compound assignment operator\n"); abort();
                }

                /* Store result back to the lvalue */
                fprintf(reader->output, "\tmovl %%eax, (%%edx)\n");
            }
            break;

        /* Postfix ++ and -- :
         * These evaluate to the *old* value of the variable,
         * then increment (or decrement) the variable in memory.
         * For now they only work with simple local variables.
         */
        case CC_EXPR_POSTINC:
        case CC_EXPR_POSTDEC:
        {
            cc_expr *sub = expr->data.unary_op.expr;
            cc_variable *var;
            /* We only support simple variables for now */
            if (sub->type != CC_EXPR_VARREF) {
                printf("Sorry, postfix ++/-- on complex expressions not yet implemented\n");
                abort();
            }
            var = (cc_variable *)sub->data.var_ref.var;

            /* emit code to load current value of var into %eax */
            /* (same as a normal VARREF load) */
            fprintf(reader->output, "\tmovl -%u(%%ebp), %%eax  # load value of %s\n",
                    (unsigned)var->block_offset, var->name);

            /* then increment/decrement the variable in memory */
            if (expr->type == CC_EXPR_POSTINC)
                fprintf(reader->output, "\taddl $1, -%u(%%ebp)  # %s++\n",
                        (unsigned)var->block_offset, var->name);
            else
                fprintf(reader->output, "\tsubl $1, -%u(%%ebp)  # %s--\n",
                        (unsigned)var->block_offset, var->name);
            break;
        }

        case CC_EXPR_VARREF:
          {
            cc_tree tree = expr->data.var_ref.var;
            if (TREE_TYPE(tree) == CC_TREE_PARAM)
            {
                cc_param *param = (cc_param *)tree;
                /* Load parameter from [ebp + 8 + index*4] */
                fprintf(reader->output, "\tmovl %d(%%ebp), %%eax\n", 8 + (param->index * 4));
            }
            else if (TREE_TYPE(tree) == CC_TREE_VAR)
            {
                cc_variable *var = (cc_variable *)tree;
                if (var->linkage == CC_LINKAGE_AUTO) {
                    /* Load local variable from [ebp - block_offset] */
                    fprintf(reader->output, "\tmovl -%lu(%%ebp), %%eax\n",
                            (unsigned long)var->block_offset);
                } else if (var->type.mode == CC_TYPE_FUNCTION
                           || var->type.array_size > 0) {
                    /* Function or array: load the address, not the value */
                    fprintf(reader->output, "\tmovl $_%s, %%eax\n", var->name);
                } else {
                    /* Load value of a global variable */
                    fprintf(reader->output, "\tmovl _%s, %%eax\n", var->name);
                }
            }
            break;
          }

        case CC_EXPR_TERNARY:
            {
                char false_label[32];
                char end_label[32];
                sprintf(false_label, "L%lu_false", (unsigned long)expr->id);
                sprintf(end_label,  "L%lu_end",   (unsigned long)expr->id);

                /* Evaluate condition */
                cc_i386gen_top(reader, expr->data.ternary.cond_expr);
                fprintf(reader->output, "\ttestl %%eax, %%eax\n");
                fprintf(reader->output, "\tjz %s\n", false_label);

                /* True branch */
                cc_i386gen_top(reader, expr->data.ternary.true_expr);
                fprintf(reader->output, "\tjmp %s\n", end_label);

                /* False branch */
                fprintf(reader->output, "%s:\n", false_label);
                cc_i386gen_top(reader, expr->data.ternary.false_expr);

                fprintf(reader->output, "%s:\n", end_label);
            }
            break;

        case CC_EXPR_SIZEOF:
            {
                size_t size;
                if (expr->data.sizeof_expr.type) {
                    size = cc_get_type_size(reader, expr->data.sizeof_expr.type) / 8;
                } else {
                    cc_type t = expr->data.sizeof_expr.expr->resolved_type;   /* <-- now from annotation */
                    size = cc_get_type_size(reader, &t) / 8;
                }
                fprintf(reader->output, "\tmovl $%lu, %%eax\n", (unsigned long)size);
            }
            break;

        default:
            printf("Unknown6 expr type %u\n", expr->type);
            abort();
    }
}

static void cc_i386gen_variable(cc_reader *reader, const cc_variable *var)
{
    int is_definition = 0;

    /* Determine if this variable is a definition (needs code/data) */
    if (var->type.mode == CC_TYPE_FUNCTION)
        is_definition = (var->block_expr != NULL);
    else
        is_definition = (var->linkage != CC_LINKAGE_EXTERN) ||
                        (var->init_expr != NULL);

    if (is_definition)
    {
        /* Emit .global only for non‑static symbols */
        if (var->linkage != CC_LINKAGE_STATIC)
            fprintf(reader->output, ".global _%s\n", var->name);

        if (var->type.mode != CC_TYPE_FUNCTION)
        {
            size_t size = cc_get_variable_size(reader, var) / 8;  /* bytes */

            /* Uninitialised, non‑static → common symbol (linker allocates BSS) */
            if (var->init_expr == NULL && var->linkage != CC_LINKAGE_STATIC)
            {
                fprintf(reader->output, ".comm _%s, %lu\n", var->name, (unsigned long)size);
                return;
            }

            /* All other data definitions: switch to data section BEFORE the label */
            fprintf(reader->output, ".data\n");
            fprintf(reader->output, ".balign 4\n");
            fprintf(reader->output, "_%s:\n", var->name);

            /* Space / initialiser */
            if (var->init_expr != NULL)
            {
                if (var->init_expr->type == CC_EXPR_CONSTANT)
                    fprintf(reader->output, ".long %lu\n", var->init_expr->data._const.numval);
                else
                    fprintf(reader->output, ".space %lu, 0\n", (unsigned long)size);
            }
            else
            {
                /* Static zero‑initialised data */
                fprintf(reader->output, ".space %lu, 0\n", (unsigned long)size);
            }

            fprintf(reader->output, ".text\n");
            return;
        }

        /* Function definition */
        fprintf(reader->output, "_%s:\n", var->name);
    }
    else
        fprintf(reader->output, "# _%s\n", var->name);

    switch (var->type.mode)
    {
    case CC_TYPE_FUNCTION:
        if (var->block_expr)
        {
            cc_i386gen_prologue(reader, var->block_expr);
            cc_i386gen_top(reader, var->block_expr);
            cc_i386gen_epilogue(reader, var->block_expr);
        }
        break;
    default:
        break;
    }
}

void cc_codegen(cc_reader *reader, const cc_expr *expr)
{
    size_t i;
    assert(expr->type == CC_EXPR_BLOCK);
    reader->curr_block = (cc_expr *)expr;
    fprintf(reader->output, "# bits 32\n");
    for (i = 0; i < expr->data.block.n_vars; i++)
        cc_i386gen_variable (reader, expr->data.block.vars[i]);
}
