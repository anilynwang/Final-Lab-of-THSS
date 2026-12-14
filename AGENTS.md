# AGENTS.md

## Project Overview

SysY-to-LLVM-IR (Lab 1) and SysY-to-MASM (Lab 2) compiler in C++17 using ANTLR 4.

## Architecture

- `grammar/`: ANTLR 4 lexer (`SysYLexer.g4`) and parser (`SysYParser.g4`) definitions for SysY.
- `src/antlr/`: Generated ANTLR 4 C++ lexer, parser, and visitor classes (regenerated via `make antlr`; excluded from `clang-format`).
- `src/ir/`: In-memory LLVM IR object model (Composite + Builder + Open-Closed patterns):
  - `Type.{h,cpp}`: Interned IR types (`void`, `label`, `i1`/`i8`/`i32`, pointers, arrays, functions).
  - `Value.{h,cpp}`: `Value`, `User`, and `Use` maintaining Def-Use chains (`replaceAllUsesWith`).
  - `Constant.{h,cpp}`: `ConstantInt`, `ConstantZero`, `ConstantArray`, `ConstantString`, `GlobalVariable`.
  - `Instruction.{h,cpp}`: Polymorphic instruction hierarchy (`BinaryInst`, `ICmpInst`, `AllocaInst`, `LoadInst`, `StoreInst`, `GetElementPtrInst`, `ZExtInst`, `BranchInst`, `ReturnInst`, `CallInst`, `PhiInst`).
  - `BasicBlock.{h,cpp}`, `Function.{h,cpp}`, `Module.{h,cpp}`: Composite IR hierarchy and `.ll` printer (typed-pointer LLVM 14 compatible).
  - `IRBuilder.{h,cpp}`: Builder facade for inserting instructions and hoisting `alloca`s to function entry blocks.
  - `Optimizer.{h,cpp}`: IR-level constant folding, algebraic simplification, and dead pure instruction elimination using Def-Use chains.
- `src/frontend/`:
  - `SymbolTable.{h,cpp}`: Scoped variable/constant symbol table and separate function table (pre-populated with `sylib` runtime declarations).
  - `ConstEvaluator.{h,cpp}`: Compile-time constant expression evaluator with 32-bit wrapping semantics.
  - `IRGenerator.{h,cpp}`: `SysYParserBaseVisitor` implementation translating SysY parse trees into in-memory LLVM IR.
- `src/backend/`:
  - `MasmCodeGen.{h,cpp}`: 32-bit x86 MASM backend (`.686p`/`.model flat`, cdecl calling convention, `.data`/`.data?` with `DUP` compression, `ICmp+Br` fusion, direct `alloca`/global memory operands, intra-block temporary slot reuse).
- `src/main.cpp`: CLI entrypoint (`compiler <input.sy> [-emit-llvm <output.ll>] [-S <output.asm>]`).

## Common Commands

- Generate ANTLR sources: `make antlr`
- Configure & build:
  - With Ninja (Ubuntu/OJ): `make compiler`
  - With Make (macOS): `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF && cmake --build build --parallel`
- Run functional tests: `make test`
- Format and verify LLVM coding style: `make format && make format-check`
- Package for GradeScope: `make package`

## Conventions

- All compiler sources live under `src/` so `CMakeLists.txt` and `tools/package.py` pick them up automatically.
- Format all hand-written C++ files under `src/` (excluding `src/antlr/`) against `.clang-format` before committing.
- Keep `build/` and `project.zip` untracked in git.
