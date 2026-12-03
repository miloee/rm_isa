	.file	"u.ll"
	.text
	.globl	u                               # -- Begin function u
	.type	u,@function
u:                                      # @u
# %bb.0:
	b .LBB0_1
.LBB0_1:                                # %x
	ret
.Lfunc_end0:
	.size	u, .Lfunc_end0-u
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
