#ifndef SYSY_FRONTEND_SYMBOLTABLE_H
#define SYSY_FRONTEND_SYMBOLTABLE_H

#include "ir/Function.h"
#include "ir/Value.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sysy {

struct Symbol {
  std::string name;
  Value *address = nullptr;
  std::vector<std::size_t> dims;
  bool isConst = false;
  bool isArrayParam = false;
  std::vector<int32_t> constValues;

  bool isArray() const { return !dims.empty(); }
  std::size_t getTotalElements() const {
    std::size_t total = 1;
    for (std::size_t d : dims) {
      total *= d;
    }
    return total;
  }
};

class SymbolTable {
public:
  SymbolTable();

  void enterScope();
  void exitScope();
  bool isGlobalScope() const { return scopes_.size() == 1; }

  void declareVariable(Symbol symbol);
  const Symbol *lookupVariable(const std::string &name) const;

  void declareFunction(const std::string &name, Function *func);
  Function *lookupFunction(const std::string &name) const;

private:
  std::vector<std::unordered_map<std::string, Symbol>> scopes_;
  std::unordered_map<std::string, Function *> functions_;
};

} // namespace sysy

#endif // SYSY_FRONTEND_SYMBOLTABLE_H
