; Issue 6: recursive macros stop at the nesting limit.
`MACRO REC
	REC
`ENDMACRO
	ORG 0
	REC
