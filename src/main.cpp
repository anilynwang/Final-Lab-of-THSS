#include "SysYLexer.h"
#include "SysYParser.h"
#include "antlr4-runtime.h"
#include "backend/MasmCodeGen.h"
#include "frontend/IRGenerator.h"
#include "ir/Optimizer.h"

#include <exception>
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char *argv[]) {
  if (argc < 2 || argv[1][0] == '-') {
    std::cerr << "Usage: compiler <input.sy> [-emit-llvm <output.ll>] "
                 "[-S <output.asm>]\n";
    return 1;
  }

  const std::string inputPath = argv[1];
  std::string llvmPath;
  std::string asmPath;
  for (int i = 2; i < argc; ++i) {
    const std::string option = argv[i];
    if (option != "-emit-llvm" && option != "-S") {
      std::cerr << "Unknown option: " << option << '\n';
      return 1;
    }
    if (i + 1 == argc || argv[i + 1][0] == '\0' || argv[i + 1][0] == '-') {
      std::cerr << "Missing output path for " << option << '\n';
      return 1;
    }
    if (option == "-emit-llvm") {
      llvmPath = argv[++i];
    } else {
      asmPath = argv[++i];
    }
  }

  if (llvmPath.empty() && asmPath.empty()) {
    std::cerr << "Specify an output with -emit-llvm or -S.\n";
    return 1;
  }

  std::ifstream inputStream(inputPath);
  if (!inputStream.is_open()) {
    std::cerr << "Failed to open input file: " << inputPath << '\n';
    return 1;
  }

  try {
    antlr4::ANTLRInputStream antlrInput(inputStream);
    SysYLexer lexer(&antlrInput);
    antlr4::CommonTokenStream tokens(&lexer);
    SysYParser parser(&tokens);

    SysYParser::ProgramContext *tree = parser.program();
    if (lexer.getNumberOfSyntaxErrors() > 0 ||
        parser.getNumberOfSyntaxErrors() > 0) {
      std::cerr << "Syntax error while parsing: " << inputPath << '\n';
      return 1;
    }

    sysy::IRGenerator generator("sysy_module");
    auto module = generator.generate(tree);

    sysy::Optimizer optimizer;
    optimizer.run(*module);

    if (!llvmPath.empty()) {
      std::ofstream llvmOut(llvmPath);
      if (!llvmOut.is_open()) {
        std::cerr << "Failed to open output file: " << llvmPath << '\n';
        return 1;
      }
      module->print(llvmOut);
    }

    if (!asmPath.empty()) {
      std::ofstream asmOut(asmPath);
      if (!asmOut.is_open()) {
        std::cerr << "Failed to open output file: " << asmPath << '\n';
        return 1;
      }
      sysy::MasmCodeGen codegen;
      codegen.emit(*module, asmOut);
    }
  } catch (const std::exception &ex) {
    std::cerr << "Compilation failed: " << ex.what() << '\n';
    return 1;
  }

  return 0;
}
