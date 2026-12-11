; Issue 2: parameters are substituted in a single pass.
; Formals are named like registers so that sequential substitution would give a different result.
`MACRO SWAP R1,R2
	MOVE R1,R0
	MOVE R2,R1
`ENDMACRO
`MACRO SAME R5
	ADD R5,R5
`ENDMACRO
	ORG 0
	SWAP R2,R3	; MOVE R2,R0 (0200) / MOVE R3,R2 (0302)
	SAME R5		; actual equal to formal: ADD R5,R5 (2505)
