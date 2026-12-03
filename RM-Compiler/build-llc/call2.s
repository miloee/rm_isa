	.file	"call.ll"
	.text
	.globl	callee                          # -- Begin function callee
	.type	callee,@function
callee:                                 # @callee
# %bb.0:
	movz r0, 1, 0
	sll r21, r21, r0
	ret
.Lfunc_end0:
	.size	callee, .Lfunc_end0-callee
                                        # -- End function
	.globl	caller                          # -- Begin function caller
	.type	caller,@function
caller:                                 # @caller
# %bb.0:
	addi r18, r18, -8
	sd r16, 0(r18)
	bl callee
	movz r0, 1, 0
	add r21, r21, r0
	ret
.Lfunc_end1:
	.size	caller, .Lfunc_end1-caller
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
