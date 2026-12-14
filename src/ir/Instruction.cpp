#include "ir/Instruction.h"

#include "ir/BasicBlock.h"
#include "ir/Function.h"

#include <cassert>

namespace sysy {

namespace {

const char *binaryOpcodeName(Instruction::Opcode op) {
  switch (op) {
  case Instruction::Opcode::Add:
    return "add";
  case Instruction::Opcode::Sub:
    return "sub";
  case Instruction::Opcode::Mul:
    return "mul";
  case Instruction::Opcode::SDiv:
    return "sdiv";
  case Instruction::Opcode::SRem:
    return "srem";
  default:
    return "";
  }
}

const char *predicateName(ICmpInst::Predicate pred) {
  switch (pred) {
  case ICmpInst::Predicate::EQ:
    return "eq";
  case ICmpInst::Predicate::NE:
    return "ne";
  case ICmpInst::Predicate::SLT:
    return "slt";
  case ICmpInst::Predicate::SGT:
    return "sgt";
  case ICmpInst::Predicate::SLE:
    return "sle";
  case ICmpInst::Predicate::SGE:
    return "sge";
  }
  return "";
}

unsigned alignmentForType(const Type *type) {
  if (type->isPointer()) {
    return 8;
  }
  return 4;
}

} // namespace

BinaryInst::BinaryInst(Opcode opcode, Value *lhs, Value *rhs,
                       BasicBlock *parent, std::string name)
    : Instruction(opcode, lhs->getType(), parent, std::move(name)) {
  addOperand(lhs);
  addOperand(rhs);
}

void BinaryInst::print(std::ostream &os) const {
  os << "  " << getRef() << " = " << binaryOpcodeName(getOpcode()) << " "
     << getType()->toString() << " " << getLHS()->getRef() << ", "
     << getRHS()->getRef() << "\n";
}

ICmpInst::ICmpInst(Predicate pred, Type *i1Type, Value *lhs, Value *rhs,
                   BasicBlock *parent, std::string name)
    : Instruction(Opcode::ICmp, i1Type, parent, std::move(name)), pred_(pred) {
  addOperand(lhs);
  addOperand(rhs);
}

void ICmpInst::print(std::ostream &os) const {
  os << "  " << getRef() << " = icmp " << predicateName(pred_) << " "
     << getLHS()->getType()->toString() << " " << getLHS()->getRef() << ", "
     << getRHS()->getRef() << "\n";
}

AllocaInst::AllocaInst(PointerType *ptrType, BasicBlock *parent,
                       std::string name)
    : Instruction(Opcode::Alloca, ptrType, parent, std::move(name)) {}

void AllocaInst::print(std::ostream &os) const {
  Type *allocType = getAllocatedType();
  os << "  " << getRef() << " = alloca " << allocType->toString() << ", align "
     << alignmentForType(allocType) << "\n";
}

LoadInst::LoadInst(Value *ptr, BasicBlock *parent, std::string name)
    : Instruction(Opcode::Load,
                  static_cast<PointerType *>(ptr->getType())->getElementType(),
                  parent, std::move(name)) {
  addOperand(ptr);
}

void LoadInst::print(std::ostream &os) const {
  os << "  " << getRef() << " = load " << getType()->toString() << ", "
     << getPointer()->getType()->toString() << " " << getPointer()->getRef()
     << ", align " << alignmentForType(getType()) << "\n";
}

StoreInst::StoreInst(Type *voidType, Value *val, Value *ptr, BasicBlock *parent)
    : Instruction(Opcode::Store, voidType, parent) {
  addOperand(val);
  addOperand(ptr);
}

void StoreInst::print(std::ostream &os) const {
  os << "  store " << getValue()->getType()->toString() << " "
     << getValue()->getRef() << ", " << getPointer()->getType()->toString()
     << " " << getPointer()->getRef() << ", align "
     << alignmentForType(getValue()->getType()) << "\n";
}

GetElementPtrInst::GetElementPtrInst(PointerType *resultType, Value *ptr,
                                     const std::vector<Value *> &indices,
                                     bool inBounds, BasicBlock *parent,
                                     std::string name)
    : Instruction(Opcode::GetElementPtr, resultType, parent, std::move(name)),
      inBounds_(inBounds) {
  addOperand(ptr);
  for (Value *idx : indices) {
    addOperand(idx);
  }
}

void GetElementPtrInst::print(std::ostream &os) const {
  auto *ptrType = static_cast<PointerType *>(getPointer()->getType());
  os << "  " << getRef() << " = getelementptr ";
  if (inBounds_) {
    os << "inbounds ";
  }
  os << ptrType->getElementType()->toString() << ", " << ptrType->toString()
     << " " << getPointer()->getRef();
  for (std::size_t i = 1; i < getNumOperands(); ++i) {
    Value *idx = getOperand(i);
    os << ", " << idx->getType()->toString() << " " << idx->getRef();
  }
  os << "\n";
}

ZExtInst::ZExtInst(Value *val, Type *destType, BasicBlock *parent,
                   std::string name)
    : Instruction(Opcode::ZExt, destType, parent, std::move(name)) {
  addOperand(val);
}

void ZExtInst::print(std::ostream &os) const {
  os << "  " << getRef() << " = zext " << getSource()->getType()->toString()
     << " " << getSource()->getRef() << " to " << getType()->toString() << "\n";
}

BranchInst::BranchInst(Type *voidType, BasicBlock *target, BasicBlock *parent)
    : Instruction(Opcode::Br, voidType, parent), isConditional_(false) {
  addOperand(target);
}

BranchInst::BranchInst(Type *voidType, Value *cond, BasicBlock *trueTarget,
                       BasicBlock *falseTarget, BasicBlock *parent)
    : Instruction(Opcode::Br, voidType, parent), isConditional_(true) {
  addOperand(cond);
  addOperand(trueTarget);
  addOperand(falseTarget);
}

BasicBlock *BranchInst::getTrueTarget() const {
  assert(isConditional_);
  return static_cast<BasicBlock *>(getOperand(1));
}

BasicBlock *BranchInst::getFalseTarget() const {
  assert(isConditional_);
  return static_cast<BasicBlock *>(getOperand(2));
}

BasicBlock *BranchInst::getUncondTarget() const {
  assert(!isConditional_);
  return static_cast<BasicBlock *>(getOperand(0));
}

void BranchInst::print(std::ostream &os) const {
  if (isConditional_) {
    os << "  br i1 " << getCondition()->getRef() << ", label "
       << getTrueTarget()->getRef() << ", label " << getFalseTarget()->getRef()
       << "\n";
  } else {
    os << "  br label " << getUncondTarget()->getRef() << "\n";
  }
}

ReturnInst::ReturnInst(Type *voidType, BasicBlock *parent)
    : Instruction(Opcode::Ret, voidType, parent) {}

ReturnInst::ReturnInst(Type *voidType, Value *val, BasicBlock *parent)
    : Instruction(Opcode::Ret, voidType, parent) {
  addOperand(val);
}

void ReturnInst::print(std::ostream &os) const {
  if (hasReturnValue()) {
    os << "  ret " << getReturnValue()->getType()->toString() << " "
       << getReturnValue()->getRef() << "\n";
  } else {
    os << "  ret void\n";
  }
}

CallInst::CallInst(Function *callee, const std::vector<Value *> &args,
                   BasicBlock *parent, std::string name)
    : Instruction(Opcode::Call, callee->getFunctionType()->getReturnType(),
                  parent, std::move(name)) {
  addOperand(callee);
  for (Value *arg : args) {
    addOperand(arg);
  }
}

Function *CallInst::getCallee() const {
  return static_cast<Function *>(getOperand(0));
}

void CallInst::print(std::ostream &os) const {
  Function *callee = getCallee();
  const FunctionType *fnType = callee->getFunctionType();
  os << "  ";
  if (hasResult()) {
    os << getRef() << " = ";
  }
  os << "call ";
  if (fnType->isVarArg()) {
    os << fnType->toString();
  } else {
    os << fnType->getReturnType()->toString();
  }
  os << " " << callee->getRef() << "(";
  for (std::size_t i = 1; i < getNumOperands(); ++i) {
    if (i > 1) {
      os << ", ";
    }
    Value *arg = getOperand(i);
    os << arg->getType()->toString() << " " << arg->getRef();
  }
  os << ")\n";
}

PhiInst::PhiInst(Type *type, BasicBlock *parent, std::string name)
    : Instruction(Opcode::Phi, type, parent, std::move(name)) {}

void PhiInst::addIncoming(Value *val, BasicBlock *bb) {
  addOperand(val);
  addOperand(bb);
}

BasicBlock *PhiInst::getIncomingBlock(std::size_t idx) const {
  return static_cast<BasicBlock *>(getOperand(idx * 2 + 1));
}

void PhiInst::print(std::ostream &os) const {
  os << "  " << getRef() << " = phi " << getType()->toString() << " ";
  for (std::size_t i = 0; i < getNumIncoming(); ++i) {
    if (i > 0) {
      os << ", ";
    }
    os << "[ " << getIncomingValue(i)->getRef() << ", "
       << getIncomingBlock(i)->getRef() << " ]";
  }
  os << "\n";
}

} // namespace sysy
