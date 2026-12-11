; Issue 5: labels defined in a macro body are local to each expansion.
; A label that is a formal parameter is not local and can be used outside the macro.
`MACRO WAIT
LOOP	NZT R1,LOOP
`ENDMACRO
`MACRO ENTRY NAME
NAME	NOP
`ENDMACRO
	ORG 0
	WAIT		; 0: NZT R1,0 (A100)
	WAIT		; 1: NZT R1,1 (A101)
	ENTRY FOO	; 2: NOP (0000)
	JMP FOO		; 3: JMP 2 (E002)
LOOP	JMP LOOP	; 4: global LOOP does not clash with the local ones (E004)
