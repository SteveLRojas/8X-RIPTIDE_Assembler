# 8X-RIPTIDE_Assembler
Simple assembler for 8X300 and 8X-RIPTIDE CPUs  

## Usage example:  
  * 8xasm -asm test.asm -bin output.bin -mif output.mif -coe output.coe  
  * 8xasm -asm test.asm -bin output.bin -mif output.mif -coe output.coe -debug  

The above example will generate the output file in 3 formats: bin , mif, and coe.    
These files are used for initalizing memory in FPGAs, which is useful when working with FPGA implementations of the supported processors.  
The output image always starts at address 0; unused words are filled with FF.  

## Building:  
  * cd RIPTIDE_Assembler && make  

The executable is created as RIPTIDE_Assembler/bin/8xasm.  

## Regression tests:  
  * cd RIPTIDE_Assembler && make test  

See [RIPTIDE_Assembler/test/README.md](RIPTIDE_Assembler/test/README.md).  

## Known issues:  
See [KNOWN_ISSUES.md](KNOWN_ISSUES.md).  
