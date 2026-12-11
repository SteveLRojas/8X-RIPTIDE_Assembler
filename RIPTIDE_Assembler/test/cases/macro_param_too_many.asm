; Issue 4: too many parameters is an error.
`MACRO TWO A,B
	MOVE A,B
`ENDMACRO
	ORG 0
	TWO R1,R2,R3
