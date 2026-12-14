#ifndef SYSY_IR_FUNCTION_H
#define SYSY_IR_FUNCTION_H

#include "ir/BasicBlock.h"
#include "ir/Type.h"
#include "ir/Value.h"

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace sysy {

class Module;

class Argument : public Value {
public:
  Argument(Type *type, std::string name, std::size_t index)
      : Value(type, std::move(name)), index_(index) {}

  std::size_t getIndex() const { return index_; }

private:
  std::size_t index_;
};

class Function : public Value {
public:
  Function(FunctionType *funcType, std::string name, Module *parent,
           bool isDeclaration = false);
  ~Function() override = default;

  FunctionType *getFunctionType() const {
    return static_cast<FunctionType *>(getType());
  }
  Type *getReturnType() const { return getFunctionType()->getReturnType(); }
  Module *getParent() const { return parent_; }
  bool isDeclaration() const { return isDeclaration_; }
  bool isUsed() const { return used_; }
  void markUsed() { used_ = true; }

  const std::vector<std::unique_ptr<Argument>> &getArguments() const {
    return arguments_;
  }
  Argument *getArgument(std::size_t idx) const { return arguments_[idx].get(); }

  const std::vector<std::unique_ptr<BasicBlock>> &getBasicBlocks() const {
    return blocks_;
  }
  BasicBlock *getEntryBlock() const {
    return blocks_.empty() ? nullptr : blocks_.front().get();
  }

  BasicBlock *createBasicBlock(const std::string &hint = "bb");
  std::string nextTempName(const std::string &prefix = "t");
  void removeUnreachableBlocks();

  std::string getRef() const override { return "@" + getName(); }
  void print(std::ostream &os) const;

private:
  Module *parent_;
  bool isDeclaration_;
  bool used_ = false;
  std::size_t nextTempId_ = 0;
  std::size_t nextBlockId_ = 0;
  std::vector<std::unique_ptr<Argument>> arguments_;
  std::vector<std::unique_ptr<BasicBlock>> blocks_;
};

} // namespace sysy

#endif // SYSY_IR_FUNCTION_H
