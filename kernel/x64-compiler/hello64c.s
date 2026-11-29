	.file	"hello64c.c"
	.text
	.globl	_start                          # -- Begin function _start
	.type	_start,@function
_start:                                 # @_start
# %bb.0:
	pushq	%rbp
	movq	%rsp, %rbp
	movl	$1, %eax
	movl	$1, %edi
	movl	$_start.msg, %esi
	movl	$43, %edx
	#APP
	syscall
	#NO_APP
	movl	$60, %eax
	xorl	%edi, %edi
	#APP
	syscall
	#NO_APP
.Lfunc_end0:
	.size	_start, .Lfunc_end0-_start
                                        # -- End function
	.type	_start.msg,@object              # @_start.msg
	.section	.rodata,"a",@progbits
	.p2align	4, 0x0
_start.msg:
	.asciz	"x64 C, ARM uzerinde derlendi (qemu-x86_64)\n"
	.size	_start.msg, 44

	.ident	"clang version 21.1.8"
	.section	".note.GNU-stack","",@progbits
	.addrsig
	.addrsig_sym _start.msg
