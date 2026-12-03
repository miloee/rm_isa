	.file	"llc-f32mul.ll"
	.text
	.globl	f                               # -- Begin function f
	.type	f,@function
f:                                      # @f
# %bb.0:                                # %entry
	lu12i r0, 0
	slli r0, r0, 12
	slli r0, r0, 12
	slli r0, r0, 12
	addi r0, r0, 63
	slli r0, r0, 12
	slli r0, r0, 12
	fmul.s r21, r21, r0
	jalr r0, r16, 0
.Lfunc_end0:
	.size	f, .Lfunc_end0-f
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
