	.file	"mem.ll"
	.text
	.globl	memtest                         # -- Begin function memtest
	.type	memtest,@function
memtest:                                # @memtest
# %bb.0:
	sd r22, 0(r21)
	ld r21, 0(r21)
	jalr r0, r16, 0
.Lfunc_end0:
	.size	memtest, .Lfunc_end0-memtest
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
