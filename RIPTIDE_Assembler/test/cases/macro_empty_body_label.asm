; A label on an instance of an empty macro is an error instead of being lost.
`MACRO EMPTY
`ENDMACRO
	ORG 0
HERE	EMPTY
	JMP HERE
