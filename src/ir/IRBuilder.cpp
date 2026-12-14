#include "ir/IRBuilder.h"

#include <cassert>
#include <memory>

namespace sysy {

std::string IRBuilder::nextName(const std::string &prefix) {
  assert(insertBlock_ && insertBlock_->getParent());
  return insertBlock_->getParent()->nextTempName(prefix);
}

AllocaInst *IRBuilder::createEntryAlloca(Type *type,
                                         const std::string &prefix) {
  Function *fn = getCurrentFunction();
  assert(fn && fn->getEntryBlock());
  BasicBlock *entry = fn->getEntryBlock();
  PointerType *ptrType = module_->getPointerType(type);
  auto inst =
      std::make_unique<AllocaInst>(ptrType, entry, fn->nextTempName(prefix));
  return static_cast<AllocaInst *>(entry->insertAlloca(std::move(inst)));
}

BinaryInst *IRBuilder::createBinary(Instruction::Opcode op, Value *lhs,
                                    Value *rhs) {
  assert(insertBlock_);
  auto inst =
      std::make_unique<BinaryInst>(op, lhs, rhs, insertBlock_, nextName());
  return static_cast<BinaryInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

BinaryInst *IRBuilder::createAdd(Value *lhs, Value *rhs) {
  return createBinary(Instruction::Opcode::Add, lhs, rhs);
}

BinaryInst *IRBuilder::createSub(Value *lhs, Value *rhs) {
  return createBinary(Instruction::Opcode::Sub, lhs, rhs);
}

BinaryInst *IRBuilder::createMul(Value *lhs, Value *rhs) {
  return createBinary(Instruction::Opcode::Mul, lhs, rhs);
}

BinaryInst *IRBuilder::createSDiv(Value *lhs, Value *rhs) {
  return createBinary(Instruction::Opcode::SDiv, lhs, rhs);
}

BinaryInst *IRBuilder::createSRem(Value *lhs, Value *rhs) {
  return createBinary(Instruction::Opcode::SRem, lhs, rhs);
}

ICmpInst *IRBuilder::createICmp(ICmpInst::Predicate pred, Value *lhs,
                                Value *rhs) {
  assert(insertBlock_);
  auto inst = std::make_unique<ICmpInst>(pred, module_->getInt1Type(), lhs, rhs,
                                         insertBlock_, nextName());
  return static_cast<ICmpInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

ZExtInst *IRBuilder::createZExt(Value *val, Type *destType) {
  assert(insertBlock_);
  auto inst =
      std::make_unique<ZExtInst>(val, destType, insertBlock_, nextName());
  return static_cast<ZExtInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

LoadInst *IRBuilder::createLoad(Value *ptr) {
  assert(insertBlock_);
  auto inst = std::make_unique<LoadInst>(ptr, insertBlock_, nextName());
  return static_cast<LoadInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

StoreInst *IRBuilder::createStore(Value *val, Value *ptr) {
  assert(insertBlock_);
  auto inst = std::make_unique<StoreInst>(module_->getVoidType(), val, ptr,
                                          insertBlock_);
  return static_cast<StoreInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

GetElementPtrInst *IRBuilder::createGEP(Value *ptr,
                                        const std::vector<Value *> &indices,
                                        bool inBounds) {
  assert(insertBlock_);
  assert(ptr->getType()->isPointer());
  assert(!indices.empty());

  Type *curType = static_cast<PointerType *>(ptr->getType())->getElementType();
  for (std::size_t i = 1; i < indices.size(); ++i) {
    assert(curType->isArray());
    curType = static_cast<ArrayType *>(curType)->getElementType();
  }
  PointerType *resultType = module_->getPointerType(curType);
  auto inst = std::make_unique<GetElementPtrInst>(
      resultType, ptr, indices, inBounds, insertBlock_, nextName("gep"));
  return static_cast<GetElementPtrInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

BranchInst *IRBuilder::createBr(BasicBlock *target) {
  assert(insertBlock_);
  auto inst = std::make_unique<BranchInst>(module_->getVoidType(), target,
                                           insertBlock_);
  return static_cast<BranchInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

BranchInst *IRBuilder::createCondBr(Value *cond, BasicBlock *trueTarget,
                                    BasicBlock *falseTarget) {
  assert(insertBlock_);
  auto inst = std::make_unique<BranchInst>(
      module_->getVoidType(), cond, trueTarget, falseTarget, insertBlock_);
  return static_cast<BranchInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

ReturnInst *IRBuilder::createRet(Value *val) {
  assert(insertBlock_);
  std::unique_ptr<ReturnInst> inst;
  if (val) {
    inst =
        std::make_unique<ReturnInst>(module_->getVoidType(), val, insertBlock_);
  } else {
    inst = std::make_unique<ReturnInst>(module_->getVoidType(), insertBlock_);
  }
  return static_cast<ReturnInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

CallInst *IRBuilder::createCall(Function *callee,
                                const std::vector<Value *> &args) {
  assert(insertBlock_);
  callee->markUsed();
  std::string name = callee->getReturnType()->isVoid() ? "" : nextName("call");
  auto inst =
      std::make_unique<CallInst>(callee, args, insertBlock_, std::move(name));
  return static_cast<CallInst *>(
      insertBlock_->appendInstruction(std::move(inst)));
}

} // namespace sysy
