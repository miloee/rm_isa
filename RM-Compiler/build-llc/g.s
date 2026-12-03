	.file	"g.ll"
	.text
	.globl	g                               # -- Begin function g
	.type	g,@function
g:                                      # @g
# %bb.0:
	lu12i r0, 0
	addi r0, r0, -1
	blt r0, r21, .LBB0_2
	jal r0, .LBB0_1
.LBB0_1:                                # %neg
	lu12i r0, 0
	addi r21, r0, -1
	jalr r0, r16, 0
.LBB0_2:                                # %pos
	lu12i r0, 0
	addi r21, r0, 1
	jalr r0, r16, 0
.Lfunc_end0:
	.size	g, .Lfunc_end0-g
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
