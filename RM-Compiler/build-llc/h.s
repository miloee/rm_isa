	.file	"h.ll"
	.text
	.globl	h                               # -- Begin function h
	.type	h,@function
h:                                      # @h
# %bb.0:
	movz r0, 0, 0
	bne r21, r0, .LBB0_2
	b .LBB0_1
.LBB0_1:                                # %x
	ret
.LBB0_2:                                # %y
	ret
.Lfunc_end0:
	.size	h, .Lfunc_end0-h
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
