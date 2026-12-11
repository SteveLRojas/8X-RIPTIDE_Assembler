; Issue 4: an empty parameter is an error.
`MACRO TWO A,B
	MOVE A,B
`ENDMACRO
	ORG 0
	TWO R1,,R2
