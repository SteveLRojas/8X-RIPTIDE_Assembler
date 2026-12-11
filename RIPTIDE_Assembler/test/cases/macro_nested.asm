; Issue 6: macros can use macros defined before or after them, parameters are passed through.
`MACRO OUTER A,B
	MIDDLE A,B
	NOP
`ENDMACRO
`MACRO MIDDLE X,Y
SKIP	INNER X
	NZT Y,SKIP
`ENDMACRO
`MACRO INNER Z
	MOVE Z,R0
`ENDMACRO
	ORG 0
	OUTER R1,R2	; 0: MOVE R1,R0 (0100) / 1: NZT R2,0 (A200) / 2: NOP (0000)
	OUTER R3,R4	; 3: MOVE R3,R0 (0300) / 4: NZT R4,3 (A403) / 5: NOP (0000)
