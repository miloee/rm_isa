	.file	"call.ll"
	.text
	.globl	callee                          # -- Begin function callee
	.type	callee,@function
callee:                                 # @callee
# %bb.0:
	lu12i r0, 0
	addi r0, r0, 1
	sll r21, r21, r0
	jalr r0, r16, 0
.Lfunc_end0:
	.size	callee, .Lfunc_end0-callee
                                        # -- End function
	.globl	caller                          # -- Begin function caller
	.type	caller,@function
caller:                                 # @caller
# %bb.0:
	addi r18, r18, -8
	sd r16, 0(r18)
	jal r16, callee
	lu12i r0, 0
	addi r0, r0, 1
	add r21, r21, r0
	ld r16, 0(r18)
	addi r18, r18, 8
	jalr r0, r16, 0
.Lfunc_end1:
	.size	caller, .Lfunc_end1-caller
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
