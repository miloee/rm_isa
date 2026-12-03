	.file	"llc-fpmix.ll"
	.text
	.globl	f                               # -- Begin function f
	.type	f,@function
f:                                      # @f
# %bb.0:                                # %entry
	fmul.d r0, r21, r22
	fdiv.d r1, r21, r22
	fadd.d r21, r0, r1
	jalr r0, r16, 0
.Lfunc_end0:
	.size	f, .Lfunc_end0-f
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
