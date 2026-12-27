# CLAMI: script language of the menus

CLAMI is the C-like language of the scripts in the menu views. The script module loads a script as text, compiles it
when it first runs, and runs it in steps between frames. This document describes the module and the grammar of the
language; the script blocks, the preprocessor and the tokens are in
[SLB](../../formats/slb.md#script-language).

Source: `src/libs/insane/clami/script/` (main header: `include/script/service.h`) and
`src/libs/insane/clami/symtable/` (`include/symtable/service.h`).

## Boundaries

- Uses: the INSANE memory and file services, the log, and the tables of builtin functions and constants that the game
  passes to `script_ParseConfig_50DBCE` (`game_builtins.c`, `game_module_consts.c`).
- Used by: SWE, which loads the scripts of a view, starts them and calls `script_Tick_510C8E` each frame
  ([SWE](../fett/swe.md)).
- Not responsible for: what the builtin functions do, and the lookup of `/KEY/fallback` texts
  ([Polyglot](polyglot.md)).

## Data flow

```mermaid
flowchart LR
    block["script block"] --> load["LoadFromText<br/>FinalizeCode"] --> entry["code entry<br/>(source text)"]
    entry --> compile["Compile<br/>(first run)"] --> code["code entry<br/>(source and compiled code)"]
    code --> execute["Execute"] --> thread["thread"]
    tick["Tick (each frame)"] --> thread
    thread <--> symbols["symbol tables"]
    thread --> builtin["builtin functions"]
```

`script_LoadFromText_50E0B5` reads a block and `script_FinalizeCode_50F5D2` preprocesses it. The first
`script_Execute_510881` compiles the entry with `script_Compile_510534`. The compiler is the interpreter in a mode that
skips every action and writes the tokens it reads in a compact form; there is no syntax tree. The body of a procedure
is a code entry of its own, created while the script is compiled, and is compiled on its first call. When compilation
fails, the error is logged and the script runs from its source text up to the error.

## Key types

| Type | Purpose |
|------|---------|
| `struct script_code_entry` | The code of one script or procedure: source text, then compiled code. |
| `struct script_code_block`, `struct script_thread` | One running script or procedure call: position, stack of states, scope. |
| `struct script_ctrl_frame` | The operands, operators and arguments of one expression. |
| `struct script_builtin_func`, `struct script_builtin_const` | Name, handler and argument count of a builtin function; name and value of a constant. |
| `struct symtable_entry`, `struct symtable_var` | One scope with the number of its parent; one variable or procedure in it. |

## Entry points

| Function | Purpose |
|----------|---------|
| `script_LoadFromText_50E0B5` | Load one script block. |
| `script_Execute_510881` | Compile the script when needed and start a thread. |
| `script_Tick_510C8E` | Run every thread until it waits or ends. |
| `script_StopThread_510913` | Stop threads by the number given when they were started. |
| `script_ReleaseString_50FE7E` | Free a script and stop its threads. |
| `script_ExecuteStep_512FD0` | The state machine of statements, for compiling and running. |
| `script_EvalExpression_51ADF5`, `script_ReduceStack_518E5D`, `script_EvalOperator_51927D` | Read an operand, apply waiting operators, compute one operator. |
| `symtable_VarFetchN_51294D`, `symtable_VarAllocN_5125EB` | Find a name through the scopes, create it in one scope. |

## Statements

```ebnf
script      = { statement } ;
statement   = block | if | while | do | for | return | declaration | expression, ( ";" | "," ) | ";" ;
block       = "{", { statement }, "}" ;
if          = "if", "(", expression, ")", statement, [ "else", statement ] ;
while       = "while", "(", expression, ")", statement ;
do          = "do", statement, "while", "(", expression, ")", ";" ;
for         = "for", "(", list, ";", list, ";", list, ")", statement ;
list        = expression, { ",", expression } ;
return      = "return", expression, ";" ;
declaration = [ "static" | "public" ], type, { variable, "," }, ( variable, ";" | procedure ) ;
variable    = name, [ "=", expression ]
            | name, "[", expression, "]", [ "=", ( "{", list, "}" | string ) ] ;
procedure   = name, "(", [ parameter, { ",", parameter } ], ")", block ;
parameter   = type, name ;
type        = "char" | "uchar" | "short" | "ushort" | "long" | "ulong" | "int" | "uint" | "string"
            | "pchar" | "pshort" | "plong" | "pint" | "#define" ;
```

- An expression may be empty. Its value is 1: `for (;;)` and `if ()` are true, and `int a=;` stores 1.
- A comma ends an expression statement as `;` does. In `if (a) b, c;` only `b` depends on the condition, and an `else`
  after it is an error.
- An `else` belongs to the nearest `if`.
- The condition of `for` is the last expression of its list. A list in the third part works from source text only: in
  compiled code it ends the script with `Syntax Error. ')' expected.`
- `break`, `continue`, `goto`, `unsigned` and `signed` are keywords without an implementation. They end the script with
  `Sorry, not implemented yet` or `Sorry, Keyword not yet implemented` in the log, also in a branch that is not taken.
- A keyword is one only where a statement or a type starts. In an expression the same word is a name, so a variable
  may be called `string`.
- In a last statement without its `;`, calls are carried out, but operators that still wait and assignments are not. The
  script then ends with `Unexpected end of file.` in the log.
- An `if` without `else` that is the body of another statement, without braces, must not be the last text of the
  code: the script ends at it with the same message.
- `#define NAME value` reaches the compiler as `#define NAME=value;`, a declaration of a variable. Its value can be
  changed by an assignment.

## Expressions

An operand is a number, a character or string literal, a name, an array element `name[expression]`, a call
`name(arguments)` or an expression in parentheses. An index and a call follow a name only: there is no `a[1][2]`, no
unary `*` and no cast. All values are signed 32-bit integers; a string is its address.

| Level | Operators | Grouping |
|------:|-----------|----------|
| 14 | `!` `~` `-` `&` (prefix) | see below |
| 13 | `*` `/` `%` | left |
| 12 | `+` `-` | left |
| 11 | `<<` `>>` | left |
| 10 | `<` `<=` `>` `>=` | left |
| 9 | `==` `!=` | left |
| 8 | `&` | left |
| 7 | `^` | left |
| 6 | `\|` | left |
| 5 | `&&` | left |
| 4 | `\|\|` | left |
| 3 | `? :` | right |
| 2 | `=` `*=` `/=` `%=` `+=` `-=` `<<=` `>>=` `&=` `^=` `\|=` | right |

`++` and `--` stand before or after a variable or element. `&name` and `&name[i]` give the address of a variable or
element.

An operator waits as long as the next one has a higher level; the end of the expression applies all waiting operators.
An index and each argument of a call are expressions of their own. The levels are those of C, but the evaluation differs
from C:

- **Parentheses apply one waiting operator.** When exactly one operator waits at `)`, the result is that of C. When
  more wait, only the last is applied; the others, and every operator that waits before the `(`, are lost with their
  left operands. In a `? :` in parentheses the `?` always waits. The parentheses of `if`, `while`, `for` and calls are
  not affected.

  | Expression | Result | In C |
  |------------|-------:|-----:|
  | `(2*3+4)` | 10 | 10 |
  | `(2+3*4)` | 12 | 14 |
  | `10+(2+3*4)` | 12 | 24 |
  | `(1==2 && 3==3)` | 1 | 0 |
  | `((1==2) && (3==3))` | 0 | 0 |
  | `10+(1?2:3)` | 2 | 12 |
  | `n=(1?2:3)` | 2, `n` is not set | 2 |

- **Of several prefix operators only the last applies**: `!!5` is 0, `!-1` is -1.
- **After a prefix `-` or `&`, each later `-` and `&` of the expression is a prefix operator too**, and what stands
  before it is lost: `-2-3` is -3, `-5+2-1` is -6. `0-2-3` is -5. A `-=` or `&=` there ends the script with
  `Syntax Error. Symbol Name expected.`
- **A prefix `++` or `--` also changes every variable after it in the expression**: with `a` 1 and `b` 5, `++a+b` is 8
  and `b` becomes 6. `b + ++a` changes `a` only.
- **`&&`, `||` and `? :` evaluate every operand**, so calls and assignments in all of them are carried out.
- **A `? :` cannot stand between `?` and `:` of another**: the script ends with `Malformed conditional expression.`, or,
  in parentheses, the inner condition decides both. After the `:` it can stand without parentheses only.
- **A compound assignment through a pointer** reads the old value from the wrong place: with `pint p`, `p[1]+=5`
  stores 5. `p[1]=value`, `++p[1]` and `p[1]++` work. An assignment to `p[1]` also logs `Variable bounds 1 exceeded`.
- **A division rounds towards 0.** By 0 it ends the script with `Attempted divide-by-zero.` -2147483648 / -1 is
  -2147483648, and its remainder 0.

An expression holds at most 14 operands and 14 operators at a time, where each prefix
operator other than `++` and `--` also counts as an operand. A call holds at most 16 arguments.

## Variables

| Type | Size | Notes |
|------|-----:|-------|
| `char`, `uchar` | 1 | |
| `short`, `ushort` | 2 | |
| `long`, `ulong`, `int`, `uint`, `string`, `#define` | 4 | the same in expressions |
| `pchar`, `pshort`, `plong`, `pint` | 4 | an address; `p[i]` reads and writes the elements it points to |

- A stored value is cut to the size of the variable. Types are not checked otherwise; a string is usually kept in a
  `long` or a `pchar`.
- An array has at least two elements: `a[]` and `a[1]` reserve two. The size is not taken from the initializer, and
  an initializer with more values than elements ends the script.
- The name of an array without an index is its address, as an argument for example.
- Reading past the end of an array logs a message and gives 0. A negative index and writing past the end end the script.
  An index of a pointer variable has no upper check.
- `name[size]="text"` copies the text into the array; the size must be at least the text length plus one.
- Names are compared with case and are at most 39 characters long.

## Scopes

A name is looked up from the innermost scope outward:

1. the thread: parameters and variables of the running procedure call;
2. the code entry: `static` variables of the procedure, kept between calls, then those of the script that defines it;
3. the view: variables and procedures of all scripts of the view and its layers;
4. the global scope: `public` variables and procedures, kept when another view is loaded.

- A variable declared at the top level of a script belongs to the view, so the scripts of the view's objects can use
  what its Enter script declares. In a block or a procedure it belongs to the thread. Blocks are no scopes.
- A variable declared again in the same scope with the same type and size is the same variable. With another type or
  size the script ends.
- When a declaration in the view, static or global scope meets an existing variable, that one and all variables after it
  in the declaration keep their values: `int a=2,b=3;` gives `b` no value when `a` exists.
- The value of an initializer goes to the variable that a lookup of the name finds. A `public` variable with the name
  of a variable of the view leaves its own value 0 and changes the other one.
- A variable declared with the name and type of a parameter is that parameter.
- A procedure does not see the variables of its caller.
- The procedures of a script are created when it is compiled, before its first statement runs, wherever they stand in
  it. They belong to the view, or to the scope that `static` or `public` names. A call may stand before the definition.
  Of two definitions with one name the last applies to all calls. There are no prototypes.
- A procedure defined inside another one is created when the outer one is called for the first time; a call before that
  does not find it. Without `static` or `public` it belongs one level further out than its definition: to the script
  when the outer procedure stands at the top level, so other scripts of the view do not find it, and to the outermost
  procedure when it is defined two levels deep.
- The names of builtin functions and constants come before those of the scripts. Functions are recognized only in front
  of `(`, so a variable may have the name of a function; a variable with the name of a constant is never read.

## Calls

- Arguments are values and are evaluated from left to right. `&name` or the name of an array lets the called function
  write to the variable.
- The number of arguments must match the definition, or the script ends with `Received wrong number of parameters.` A
  negative count in the table of builtin functions is the least number.
- An argument may be empty, with the value 1, but not the first one when others follow: `f(,1)` ends the script.
- A procedure without `return` gives the value of the last expression it evaluated.
- An unknown name ends the script with `Unknown operand` or `Error calling function` in the log.

## Builtin functions with coordinates

`game_BuiltinFuncs_60B470` lists all builtin functions and `game_AppConstants_60C0B8` the constants of SWE; the game
adds constants for its settings and texts. These functions take or return positions, in pixels of the menu screen:

| Function | Arguments with positions |
|----------|--------------------------|
| `obj_ObjectSetVal(object, property, ...)`, `obj_ObjectGetVal(object, property, ...)` | by property, see below |
| `gra_RefreshRect(x, y, width, height)` | all |
| `gra_DrawRect(x, y, width, height, color)`, `gra_DrawBox`, `gra_DrawRectAlpha`, `gra_DrawBoxAlpha` | 1 to 4 |
| `gra_DrawLine(x1, y1, x2, y2, color)` | 1 to 4 |
| `gra_XYPrintf(x, y, color, mode, flags, format, ...)` | 1 and 2 |
| `anm_AnimPlay(base path, file name, fps, x, y, width, height, loops)` | 4 to 7 |
| `ctl_MouseSetXY(x, y)` | all |
| `obj_ObjectActivate(object, x, y, button, previous button, reserved)` | 2 and 3 |
| `ctl_MouseGetX()`, `ctl_MouseGetY()` | the result |

| Property | Arguments 3 to 6 |
|----------|------------------|
| `OBJECT_SETVAL_bounds`, `OBJECT_GETVAL_bounds` | x, y, width, height |
| `OBJECT_SETVAL_slide` | x and y of the target, delay and duration in milliseconds; graphic and text objects only |
| `OBJECT_SETVAL_polypoint`, `OBJECT_GETVAL_polypoint` | corner 0 to 3, x, y |
| `GRAPHIC_SETVAL_source_cr`, `GRAPHIC_GETVAL_source_cr` | left, top, width, height in the image |
| `TEXT_GETVAL_text_bottom` | argument 3: y of the end of the text less the current slide; argument 4: y of the end |

A `GETVAL` call takes addresses, or `NULL` for a value that is not needed; the corner of a polypoint is a value.
`SCROLL_SETVAL_scroll_y` and `SCROLL_GETVAL_scroll_y` use a row number, not pixels.

## Lifecycle

- Init: the game sets room for 200 code entries and 35 threads before the module starts.
- View change: SWE stops all threads, frees the scope of the view and loads the new scripts. `public` names stay.
- Per frame: SWE starts the Loop scripts when none is running, then `script_Tick_510C8E` runs each thread until it calls
  a function that waits or changes the view (`Sleep`, `Delay`, `ViewGoto`), ends, or has taken 50,000 steps. After that
  many steps the running script or procedure is stopped with `Thread stuck in loop`; the caller of a procedure goes on.
- Shutdown: `script_Cleanup_50DDC0` frees all entries and threads.

## Threading

Called from the game thread only. The threads of the scripts take turns inside `script_Tick_510C8E`; a procedure call is
a thread of its own, and its caller waits for it.

## Invariants and pitfalls

- An error ends the script and the calls it is in; the other scripts go on.
- The body of a procedure ends at the brace that matches its `{`. The search skips comments but does not know strings:
  a brace in a string counts, and `//` or `/*` in a string hides the text after it.
- The states of nested statements, expressions and calls share a stack of 50 for each thread.

## Differences from the original

The guards of loading and preprocessing are described with the
[script blocks](../../formats/slb.md#script-blocks) and the [preprocessor](../../formats/slb.md#preprocessor). The
compiler, the interpreter and the symbol tables behave as in the original, except for three guards:

- `/` and `%` by 0 end the script, as `/=` and `%=` always did, and a division by -1 cannot overflow
  (`script_EvalOperator_51927D`). The original stopped with an exception.
- The mark under the line of an error is left out when the error lies behind the end of the printed line, which has
  at most 80 characters (`script_ReportError_511079`). The original wrote it all the same, from column 88 on outside
  the buffer of the line.
- A script whose compiled code has a jump behind the first 32,767 bytes is not compiled: the log says
  `Not enough Space to compile script.`, and the script runs from its source text (`script_EmitJump_519DC8`). The
  original wrote such a jump in front of its buffer. The largest script of the game takes about 16,000 bytes.

## See also

- [`src/tests/clami/examples.txt`](../../../src/tests/clami/examples.txt): short scripts for the rules of this document
  with their results in the game; the unit test `test_clami` runs them.
- [SLB](../../formats/slb.md): script blocks, preprocessor, tokens.
- [SWE](../fett/swe.md): when the scripts of a view run.
- [Polyglot](polyglot.md): the texts shown for `/KEY/fallback` strings.
