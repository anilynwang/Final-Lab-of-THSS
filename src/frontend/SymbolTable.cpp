#include "frontend/SymbolTable.h"

#include <cassert>

namespace sysy {

SymbolTable::SymbolTable() {
  enterScope();
}

void SymbolTable::enterScope() {
  scopes_.emplace_back();
}

void SymbolTable::exitScope() {
  assert(scopes_.size() > 1);
  scopes_.pop_back();
}

void SymbolTable::declareVariable(Symbol symbol) {
  std::string key = symbol.name;
  scopes_.back()[key] = std::move(symbol);
}

const Symbol *SymbolTable::lookupVariable(const std::string &name) const {
  for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
    auto found = it->find(name);
    if (found != it->end()) {
      return &found->second;
    }
  }
  return nullptr;
}

void SymbolTable::declareFunction(const std::string &name, Function *func) {
  functions_[name] = func;
}

Function *SymbolTable::lookupFunction(const std::string &name) const {
  auto it = functions_.find(name);
  return it != functions_.end() ? it->second : nullptr;
}

} // namespace sysy
