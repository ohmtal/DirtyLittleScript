# Dirty Little Script (DLS)

i take a look on a different attempt:  using Flatten Tape

*Note on Highlighting:* DLS does not have `--` for comments only `#` so here I use
**TCSH** highlighter. 

This time it should be really small.

- Lexer: Traditional Tokenizer
- Value: 16 Byte typed with union 
- Parser: Pratt 
- VM: Flatten Tape
- Functionmap from DreiZehn (SymbolTable to function map)

## Features:
- Identifer
    - [X] c-function
    - [X] const
    - [X] var (only globals!)
- [X] Literals int/string
- [X] Math `+` `-` `*` `/` 
- [X] Compare `==` `!=` `<` `>` `<=` `>=`
- [X] C-Function Calls 
    - [X] nested with , and ()
    - [X] reverse order POP_STACK)
- [X] If, Elif, else
- [X] Define 
- [X] While 
- Assign `=` 
    - [X] globals

### Time run test_var.dls the first time (2026-10-31)

- using while 
- using math like `a = a + 1` since i dont have inline assign like ++ or *=
- Release with debug

```
 Performance counter stats for './dlsDemo scripts/test_var.dls':

    41,670,890,908      cycles:u                                                              
    80,278,726,253      instructions:u                                                        
    12,138,309,314      branches:u                                                            
        28,661,639      branch-misses:u                                                       
         1,434,520      L1-icache-load-misses:u                                               

      13.562182971 seconds time elapsed

      13.506357000 seconds user
       0.003825000 seconds sys

```

### Same Script with AST-Interpreter DreiZehn

```
 Performance counter stats for './DreiZehn dls/scripts/test_var.dls':

    18,740,336,533      cycles:u                                                              
    52,433,298,431      instructions:u                                                        
    12,751,720,010      branches:u                                                            
         6,225,244      branch-misses:u                                                       
           475,395      L1-icache-load-misses:u                                               

       6.115660131 seconds time elapsed

       6.075584000 seconds user
       0.003937000 seconds sys
```

### Same with ByteCode DreiZehn:

```
 Performance counter stats for './DreiZehn -bc dls/scripts/test_var.dls':

    11,001,946,125      cycles:u                                                              
    33,558,293,791      instructions:u                                                        
     4,289,213,272      branches:u                                                            
        14,701,883      branch-misses:u                                                       
           635,983      L1-icache-load-misses:u                                               

       3.598581406 seconds time elapsed

       3.575701000 seconds user
       0.000997000 seconds sys
       
```
    
So DreiZehn is much faster - i spend a lot of time to optimize it ;) The while 
loop is simular to what i do in DreiZehn bytecode, so I'am  relative sure it's 
the DreiZehn  Variable Pointer Cache and only 8 byte for value instead of 16.
For first run ever 13,50 it's not so bad - still beat python on that ;) 

## Features continue:

- [X] basic array 
- [X] And / Or 
- [X] bit: and, or, xor, shl, shr
- [X] fn lamda like without name , parameters or return value *haha*
- Done and ready for cleanup push? << NOT!

## SDL Test Starfield:
### Bugs
- [X] CRIT: Array is not working !!!! POINT_X[1] = 1; POINT_Y[1] = 2; POINT_X[1] becomes 2?!
- [X] fn NOT working! Test with function calls << it is! it did not find the variables!!!
- [X] inside "#" disable the code ! << tested works ?! 

### Todos:
- [X] write readme 
- [X] write examples
- [X] write cheat sheet 
- [X] rewrite SymbolTable/map lookup to register based vector for the global variables
    - [X] variables ==> double speed on test_var ! 6.690010350 seconds time elapsed
    
- [X] i broke the parser someewhere - since variable registers? - test does not pass! 
    - **NOTE** when i run it single it pass! There must be chunk left from previous run!
    - reset all global vectors build in VM !
        - [X] VariableStorage - a new one every time << did not fix it!
        - [X] It's the contant `define foo` this breaks the following !!!
              NEVER use lowercase with define !! :P ***it's not a bug***
    - cause assert stack overflow: `mySrc = R"( if; 1 < 2; 40; end; )"; std::cout << mySrc << "  =  " << Run(mySrc) << "\n";`
    - unhandled token LSquare =>  `mySrc = R"( foo[110] = 10; print "10==" foo[110] )"; Run(mySrc);`
    - Unhandled Token: Assign => ` foo = function ; print str::strlen "HUHU";;`
    - Unhandled Token: Assign => somewhere in:  *Comment test*
    
- [X] add parse error  constansPointer ==> peek Assign or '[' or move the constant to bottom   

- [X] remove define again! was a bad hack fest anyway 

- [X] cache c-function pointer on tape.<< NOT FASTER!

- [X] Critical: create a endless loop!!!! `fn = function; print "hello World";;`
    also only `fn` create a endless loop


- [X] on assing array, it  must be copied .. bad grow if used a lot .. 

- --------------- TAGGED 0.3 ---------------

- [X] Syntax is done remove unused tokens
    
- [X] funny: `i = 0; while i < 100; i++;;` gived an unhandled "end" error
because `i++` is invalid ?! fixed after removing unused token! 

- [X] changed array assign copy on save global 

- Features completed ?! 
        
- --------------- TAGGED 0.4 ---------------

- [X] Added forRange
- [X] Added curly constuctor        
- [X] Bug in Array setAssigned

This works fine:
```
InitRects = function
    forRange i 100
        Rects[i] = { (math::random 0 500) (math::random 0 500) 30 30 }
        Colors[i] = { (math::random 0 255) (math::random 0 255) (math::random 0 255) 255 }
        Filled[i] = math::random 0 1
    end
end
```
Copy and Count up! some seconds later fps is at 0! 
I need to hack in Rects[i][0] would by nive like in DreiZehn
but for now i need to find out where the counter get out of sync!
and i guess the free slot lookup is what it makes so slow.
```
MoveRects = function
    forRange i 100
        r = Rects[i]
        r[0] = r[0] + 0.1
        r[1] = r[1] + 0.1
        Rects[i] = r
    end
end
```
        
- [X] add a line counter for ParseError using EOLToken! 

- [X] i tried to change the assign for multidimensional array but writing 
directly to tape is a bitch ;) So this would work i guess: arr[10 10] NOT! 
make a LSquare / RSquare loop!! so we get arr[10][10] like i wanted it. I should 
put this in a extra function ,,,, should work with peek forward 
    - [X] parser loop []
    - [X] VM Save
        - [X] detect dimension
        - [X] save loop with auto create ...
    - [X] VM Load
        - [X] detect dimension
        - [X] load loop  - heavy shit and save is harder lol - will by slow i guess
    
- [X] forRange count as argument        


- [X] math/str also as header with IMPL
    
    
- [X] changed VM loop to threaded .. nearly as fast as DreiZehn ByteCode in BaseFlux :)
    
- [X] changed from union Slot to flat U32
- [X] hybrid header only or lib

- [X] add help for functions and globals 
  
- --------------- TAGGED 0.6 ---------------

- [X] Dot object Access with Marshall System \o/
- [X] ArenaAllocator for "soft" Garbage Collection
- [X] Optimized forRange test_var is 2.2sec now!
- [X] ignore linebreak with '\' 
    
- <<< intern 0.61 -------
- [X] optimize Marshall lookup 
        - test_var (without ++/--): 2.7 sec, test_struct: about 6 sec 
        - changed to lookup and save/load by register => 7 sec without cache
        - inline cache using `BIT 31` on symid  => 4.2sec 
        
- Benchmarks (Release O3 / output redirected / best of 3):
    - test_var: 2.002u 0.002s 0:02.01 99.5%
    - test_struct: 3.824u 0.001s 0:03.83 99.7
    - fibo: 0.820u 0.003s 0:00.82 100.0%
    - DreiZehn/counter: 4.926u 0.001s 0:04.93 99.7%
    - (sdl) Starfield bench: 5.834u 0.222s 0:06.29 96.1% << lucky binary!!

    
- [X] ForRange
    - the iter variable should be also on stack - much faster than 
    - break/continue need to pop the stack !! 
        
- [X] STACK underflow when: `foo = function;; print foo` because nothing is pushed!
while `foo = function; return 1;; print foo` works fine. 
    - I need to check we got a return value and if not return 0.
    - i added    `if (STACK_SIZE() == 0 ) { PUSH_STACK(Value(0)); }` on op_return
    - not sure if it cause a stack problem, but it fix the underflow
        
- [X] Wrapper for Variables.
    - at the moment i do:
        - `var_frametime   = vm.Variables.reserveGlobal(DLS::SymbolTable::insert( "flux::ft" ));`
        - `vm.Variables.saveGlobal(var_frametime, DLS::Value(BaseFlux::getFrameTime() * 100.0));`
        - and could also use `getGlobal` 
    - and Marshall is:
        - `float foo = 47.11;`
        - `DLS::Marshall::ValueTranslator testTrans(&foo);`
        - `testTrans.saveValue(DLS::Value(815.1));`
        - `Value vFoo; testTrans.loadValue(vFoo)`
    - goal is:
        - `float x = 0.f;float y = 100.f`
        - `std::vector vars = {{"x", &x}, {"y", &y}};`
        - `VM vm; CompileExpression(vm,vars, "x = math::randomf; return x+y;");`
        - `printf("Result is: %f", RunExpression(vm, vars).getFloat())`
    
    - finally it's => dls/extras/Expressions.h and expressionDemo/src/main.cpp
    
- Benchmarks (Release O3 / output redirected / best of 3):
    - test_var: 1.997u 0.004s 0:02.00 99.5%
    - test_struct: 3.916u 0.002s 0:03.92 99.7% 
    - fibo: 0.801u 0.003s 0:00.80 100.0%
    - DreiZehn/counter: 4.892u 0.001s 0:04.90 99.7%
    - (sdl) Starfield bench: 5.918u 0.198s 0:06.31 96.6%
    - All passed :)
    
- <<< intern 0.62 ------- 0.63 -->

- [X] also changed the Run(string) to return a Value
    
- [X] baseFlux: check why it randomly crash:
    - do some Expressions tests 
    - switch and on starfield there is a good chance..
    - i guess it's something i put out of VM 
    - it's the **CurrentVM** - was a bad idea ;) 
    - [X] removed all CurrentVM links and marked with 
    - [X] the clean solution would be adding vm ref on each cfunction call! 
    - [X] FIXME CurrentVM 
        - [X] baseFlux: flux::size
        - [X] array::count
        - [X] help::glob
   
   
- [X] Threadsafe parallel vm run
    - VM should be ok since Variables are all inside VM 
    - [X] check parser is not safe because of global variables for status. 
    - [X] SymbolTable and StringTable need mutexes 

- [X] Added inline math assign for common variables    
- [X] Optimized forRange - but not faster 
- [X] Changed all common math to a templete function - not faster 
- [X] Changed getGlobal and POP_STACK to const Value& - a bit faster
- [X] optimized a lot of other stuff and rolled back because i became slower
- [X] Changed wherever possible to const Value& - a bit faster

- Benchmarks (Release O3 / output redirected / best of 3):
    - test_var: 1.916u 0.001s 0:01.92 99.4%
    - _test_var_: 1.483u 0.002s 0:01.48 100.0%
    - test_struct: 3.775u 0.002s 0:03.78 99.7%
    - fibo: 0.806u 0.003s 0:00.81 98.7%
    - counter: 3.716u 0.002s 0:03.72 99.7% << ForRange change did something ;)
    - (sdl) Starfield bench: 5.918u 0.185s 0:06.33 96.2%
    - All passed :)
    
- <<< intern 0.63 ------- 0.64 -->>
- [X] docu parser and added more sub functions 
- [X] ported tape dump from DreiZehn and make it nice :) (used in BaseFlux)

- <<< intern 0.64 ------- 0.70 -->>

- Benchmarks (Release O3 / output redirected / best of 3):
    - test_var: 1.977u 0.000s 0:01.97 100.0%
    - _test_var_: 1.526u 0.000s 0:01.52 100.0%
    - test_struct: 3.676u 0.006s 0:03.68 99.7% 
    - fibo: 0.841u 0.003s 0:00.84 100.0%
    - (sdl) Starfield bench: 5.694u 0.159s 0:06.05 96.5% 
    - All passed :)


- **feature complete** add stuff to DreiZehn and i did more here than i should ;)


- <<< TAG 0.7 ------- 0.71 -->>

- [X] moved stack inside the VM::run

- [X] upgaded lexer with whitespace check

- [X] Threadsafe ArenaAllocator

- [X] Added Atomic to Marhall

- [X] funny but better than nothing. shell script like "$1" for local arguments 
            << killed the speed ? push/pop std::vector every time 

- [X] ""==0 is true!!! : upgraded getDouble/String from DreiZehn.

- [X] "//" not only on line start

- [X] no parse errors inside a function or is it the missing end? 
        - it says variable not found in runtime ?! 

- [X] really miss TernaryExpression ?: \o/


- [X] Unary "!" and "-" and "~" is missing 
- [X] `t*(t&16384?7:5)*(3-(3&t>>9)+(3&t>>8))>>(3&-t>>(t&4096?2:16))|t>>3` 
    - because i have no unary : unhandled token "-"
    - i have fixed this in DreiZehn but do i also get it here without Ast? must! 
    - MUST have also the unaray "!" NOT 
    
        
        
- [X] Same on DreiZehn! => `a=1;b=2;c=true?a:b` << Invalid Identifier: a:b
    - why does it think it's an identifier ? 
    - identifier should NOT start with ":"
    - only double "::" inside allowed 
    
- [X] ported Trampolin from DreiZehn :)

- git commit -a -m "0.71 completed"; git push; git tag -a 0.71 -m "version 0.71"; git push --tags

- <<< TAG 0.71 ------- 0.72 -->>

- [X] registerField return this so it can be chained  
- [X] added const for string and number Literals

- [X] add mapping for function readonly variables. `foo = function($a,$b) //a == 0, b == 1`

## maybe :

- [ ] std::ranges::copy for local stack ? - but i does not count the variables.
    - when i continue a can make local vars .. lol 

- [ ] save tape
    - SymbolTable
    - Variables::mGlobalsLookup
    - Variables::mGlobalsRegister
    - Variables::mLiteralsRegister
    - Variabes::mFunctions
    - Variabes::mReturnStack
    - VM::tape

    
### maybe maybe 

- NO: I think about rewriting to register based VM. Docu in core/RegMan.h
- NO: I think about upgrading - or i do the syntax change in DreiZehn ?
    - if i really rewrite parser and add a Ast i should think about Register bases OPCODE
    - to be more powerfull and flexible i need a AST again 
        - a big problem is, no assign return a value because it's difficult
        to keep track of the "requested" values and risk stack Garbage
    - the syntax to enable multiline without the '\' stuff
        - paren usage for calls separated with ',' 
            - function call example: `Foo::bar(10,20,30);`
            - forRange(i, 20) ... end;
        - enable multiline: semicolon will be required to end a statement
    - script functions with parameters local variables 
        - need to rename the current lamda style 
        
- YES: see also above: Save a Tape - i need everything which is created on parser 
    - how to make sure all functions are avaliable ?! When it's parsed everything 
        is checked but in Bytecode - i also need this infos or risk a crash ?!
        i could save a list when   if (FunctionMap::IsCFunction(symId))  is done. 
        and check it when the bytecode is loaded. 
    - File Identifer and  Version Nummber 
    - SymbolTable  for names: op_cfunc use it
    - StringTable?? not sure - guess not 
    - Variables: mGlobalsRegister - also lookup ? 
    - tape 
