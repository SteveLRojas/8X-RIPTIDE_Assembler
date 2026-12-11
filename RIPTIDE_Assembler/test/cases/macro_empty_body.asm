; Issue 7: a macro with an empty body produces no code.
`MACRO EMPTY
`ENDMACRO
	ORG 0
	EMPTY
	NOP		; 0: NOP (0000)
	EMPTY
	RET		; 1: RET (AF00)
