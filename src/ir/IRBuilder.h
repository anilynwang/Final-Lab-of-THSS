#ifndef SYSY_IR_IRBUILDER_H
#define SYSY_IR_IRBUILDER_H

#include "ir/BasicBlock.h"
#include "ir/Function.h"
#include "ir/Instruction.h"
#include "ir/Module.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sysy {

class IRBuilder {
public:
  explicit IRBuilder(Module *module) : module_(module) {}

  Module *getModule() const { return module_; }
  BasicBlock *getInsertBlock() const { return insertBlock_; }
  Function *getCurrentFunction() const {
    return insertBlock_ ? insertBlock_->getParent() : nullptr;
  }

  void setInsertPoint(BasicBlock *bb) { insertBlock_ = bb; }

  ConstantInt *getInt32(int32_t value) { return module_->getInt32(value); }
  ConstantInt *getInt1(bool value) { return module_->getInt1(value); }

  AllocaInst *createEntryAlloca(Type *type, const std::string &prefix = "v");

  BinaryInst *createAdd(Value *lhs, Value *rhs);
  BinaryInst *createSub(Value *lhs, Value *rhs);
  BinaryInst *createMul(Value *lhs, Value *rhs);
  BinaryInst *createSDiv(Value *lhs, Value *rhs);
  BinaryInst *createSRem(Value *lhs, Value *rhs);

  ICmpInst *createICmp(ICmpInst::Predicate pred, Value *lhs, Value *rhs);
  ZExtInst *createZExt(Value *val, Type *destType);

  LoadInst *createLoad(Value *ptr);
  StoreInst *createStore(Value *val, Value *ptr);
  GetElementPtrInst *createGEP(Value *ptr, const std::vector<Value *> &indices,
                               bool inBounds = true);

  BranchInst *createBr(BasicBlock *target);
  BranchInst *createCondBr(Value *cond, BasicBlock *trueTarget,
                           BasicBlock *falseTarget);
  ReturnInst *createRet(Value *val = nullptr);
  CallInst *createCall(Function *callee, const std::vector<Value *> &args);

private:
  BinaryInst *createBinary(Instruction::Opcode op, Value *lhs, Value *rhs);
  std::string nextName(const std::string &prefix = "t");

  Module *module_;
  BasicBlock *insertBlock_ = nullptr;
};

} // namespace sysy

#endif // SYSY_IR_IRBUILDER_H
