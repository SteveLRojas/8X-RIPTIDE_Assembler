; Issue 1: a bare `ENDMACRO does not remove the next line.
`MACRO FOO
	NOP
`ENDMACRO
	ORG 0
	FOO		; 0: NOP (0000)
	RET		; 1: RET (AF00)
`MACRO BAR
	RET
`ENDMACRO BAR
	BAR		; 2: RET (AF00)
