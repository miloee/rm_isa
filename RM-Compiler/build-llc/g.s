	.file	"g.ll"
	.text
	.globl	g                               # -- Begin function g
	.type	g,@function
g:                                      # @g
# %bb.0:
	movz r1, 65535, 1
	movz r0, 65535, 0
	or r0, r0, r1
	movz r1, 65535, 2
	or r0, r0, r1
	movz r1, 65535, 3
	or r0, r0, r1
	blt r0, r21, .LBB0_2
	b .LBB0_1
.LBB0_1:                                # %neg
	movz r1, 65535, 1
	movz r0, 65535, 0
	or r0, r0, r1
	movz r1, 65535, 2
	or r0, r0, r1
	movz r1, 65535, 3
	or r21, r0, r1
	ret
.LBB0_2:                                # %pos
	movz r21, 1, 0
	ret
.Lfunc_end0:
	.size	g, .Lfunc_end0-g
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
