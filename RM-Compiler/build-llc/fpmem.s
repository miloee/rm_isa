	.file	"llc-fpmem.ll"
	.text
	.globl	f                               # -- Begin function f
	.type	f,@function
f:                                      # @f
# %bb.0:                                # %entry
	addi r18, r18, -8
	sd r21, 0(r18)
	ld r21, 0(r18)
	addi r18, r18, 8
	jalr r0, r16, 0
.Lfunc_end0:
	.size	f, .Lfunc_end0-f
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
