; Issue 3: tabs are accepted between the macro name and the parameters.
`MACRO	PAIR	A,	B
	MOVE A,B
`ENDMACRO
	ORG 0
	PAIR	R1,	R2	; MOVE R1,R2 (0102)
	PAIR R3 , R4	; MOVE R3,R4 (0304)
