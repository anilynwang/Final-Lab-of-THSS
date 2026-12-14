#include "ir/Function.h"

#include "ir/Module.h"

#include <algorithm>
#include <queue>
#include <unordered_set>

namespace sysy {

Function::Function(FunctionType *funcType, std::string name, Module *parent,
                   bool isDeclaration)
    : Value(funcType, std::move(name)),
      parent_(parent),
      isDeclaration_(isDeclaration) {
  const auto &paramTypes = funcType->getParamTypes();
  for (std::size_t i = 0; i < paramTypes.size(); ++i) {
    arguments_.push_back(std::make_unique<Argument>(
        paramTypes[i], "arg" + std::to_string(i), i));
  }
}

BasicBlock *Function::createBasicBlock(const std::string &hint) {
  std::string label =
      blocks_.empty() ? hint : (hint + "." + std::to_string(nextBlockId_++));
  auto bb = std::make_unique<BasicBlock>(parent_->getLabelType(),
                                         std::move(label), this);
  BasicBlock *raw = bb.get();
  blocks_.push_back(std::move(bb));
  return raw;
}

std::string Function::nextTempName(const std::string &prefix) {
  return prefix + std::to_string(nextTempId_++);
}

void Function::removeUnreachableBlocks() {
  if (blocks_.empty()) {
    return;
  }
  std::unordered_set<BasicBlock *> reachable;
  std::queue<BasicBlock *> worklist;
  BasicBlock *entry = blocks_.front().get();
  reachable.insert(entry);
  worklist.push(entry);

  while (!worklist.empty()) {
    BasicBlock *cur = worklist.front();
    worklist.pop();
    for (BasicBlock *succ : cur->getSuccessors()) {
      if (reachable.insert(succ).second) {
        worklist.push(succ);
      }
    }
  }

  blocks_.erase(std::remove_if(blocks_.begin(), blocks_.end(),
                               [&](const std::unique_ptr<BasicBlock> &bb) {
                                 return reachable.count(bb.get()) == 0;
                               }),
                blocks_.end());
}

void Function::print(std::ostream &os) const {
  const FunctionType *fnType = getFunctionType();
  if (isDeclaration_) {
    os << "declare " << fnType->getReturnType()->toString() << " " << getRef()
       << "(";
    const auto &params = fnType->getParamTypes();
    for (std::size_t i = 0; i < params.size(); ++i) {
      if (i > 0) {
        os << ", ";
      }
      os << params[i]->toString();
    }
    if (fnType->isVarArg()) {
      if (!params.empty()) {
        os << ", ";
      }
      os << "...";
    }
    os << ")\n";
    return;
  }

  os << "define dso_local " << fnType->getReturnType()->toString() << " "
     << getRef() << "(";
  for (std::size_t i = 0; i < arguments_.size(); ++i) {
    if (i > 0) {
      os << ", ";
    }
    os << arguments_[i]->getType()->toString() << " "
       << arguments_[i]->getRef();
  }
  os << ") {\n";
  for (const auto &bb : blocks_) {
    bb->print(os);
  }
  os << "}\n";
}

} // namespace sysy
