; Defining two macros with the same name is an error.
`MACRO FOO
	NOP
`ENDMACRO
`MACRO FOO
	RET
`ENDMACRO
	ORG 0
