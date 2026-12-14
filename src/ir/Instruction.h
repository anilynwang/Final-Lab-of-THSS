#ifndef SYSY_IR_INSTRUCTION_H
#define SYSY_IR_INSTRUCTION_H

#include "ir/Type.h"
#include "ir/Value.h"

#include <ostream>
#include <string>
#include <vector>

namespace sysy {

class BasicBlock;
class Function;

class Instruction : public User {
public:
  enum class Opcode {
    Add,
    Sub,
    Mul,
    SDiv,
    SRem,
    ICmp,
    Alloca,
    Load,
    Store,
    GetElementPtr,
    ZExt,
    Br,
    Ret,
    Call,
    Phi,
  };

  Instruction(Opcode opcode, Type *type, BasicBlock *parent = nullptr,
              std::string name = "")
      : User(type, std::move(name)), opcode_(opcode), parent_(parent) {}
  ~Instruction() override = default;

  Opcode getOpcode() const { return opcode_; }
  BasicBlock *getParent() const { return parent_; }
  void setParent(BasicBlock *parent) { parent_ = parent; }

  bool isTerminator() const {
    return opcode_ == Opcode::Br || opcode_ == Opcode::Ret;
  }
  bool hasResult() const { return !getType()->isVoid(); }

  virtual void print(std::ostream &os) const = 0;

private:
  Opcode opcode_;
  BasicBlock *parent_;
};

class BinaryInst : public Instruction {
public:
  BinaryInst(Opcode opcode, Value *lhs, Value *rhs, BasicBlock *parent,
             std::string name = "");

  Value *getLHS() const { return getOperand(0); }
  Value *getRHS() const { return getOperand(1); }

  void print(std::ostream &os) const override;
};

class ICmpInst : public Instruction {
public:
  enum class Predicate {
    EQ,
    NE,
    SLT,
    SGT,
    SLE,
    SGE,
  };

  ICmpInst(Predicate pred, Type *i1Type, Value *lhs, Value *rhs,
           BasicBlock *parent, std::string name = "");

  Predicate getPredicate() const { return pred_; }
  Value *getLHS() const { return getOperand(0); }
  Value *getRHS() const { return getOperand(1); }

  void print(std::ostream &os) const override;

private:
  Predicate pred_;
};

class AllocaInst : public Instruction {
public:
  AllocaInst(PointerType *ptrType, BasicBlock *parent, std::string name = "");

  Type *getAllocatedType() const {
    return static_cast<PointerType *>(getType())->getElementType();
  }

  void print(std::ostream &os) const override;
};

class LoadInst : public Instruction {
public:
  LoadInst(Value *ptr, BasicBlock *parent, std::string name = "");

  Value *getPointer() const { return getOperand(0); }

  void print(std::ostream &os) const override;
};

class StoreInst : public Instruction {
public:
  StoreInst(Type *voidType, Value *val, Value *ptr, BasicBlock *parent);

  Value *getValue() const { return getOperand(0); }
  Value *getPointer() const { return getOperand(1); }

  void print(std::ostream &os) const override;
};

class GetElementPtrInst : public Instruction {
public:
  GetElementPtrInst(PointerType *resultType, Value *ptr,
                    const std::vector<Value *> &indices, bool inBounds,
                    BasicBlock *parent, std::string name = "");

  Value *getPointer() const { return getOperand(0); }
  bool isInBounds() const { return inBounds_; }

  void print(std::ostream &os) const override;

private:
  bool inBounds_;
};

class ZExtInst : public Instruction {
public:
  ZExtInst(Value *val, Type *destType, BasicBlock *parent,
           std::string name = "");

  Value *getSource() const { return getOperand(0); }

  void print(std::ostream &os) const override;
};

class BranchInst : public Instruction {
public:
  // Unconditional branch.
  BranchInst(Type *voidType, BasicBlock *target, BasicBlock *parent);
  // Conditional branch.
  BranchInst(Type *voidType, Value *cond, BasicBlock *trueTarget,
             BasicBlock *falseTarget, BasicBlock *parent);

  bool isConditional() const { return isConditional_; }
  Value *getCondition() const {
    return isConditional_ ? getOperand(0) : nullptr;
  }
  BasicBlock *getTrueTarget() const;
  BasicBlock *getFalseTarget() const;
  BasicBlock *getUncondTarget() const;

  void print(std::ostream &os) const override;

private:
  bool isConditional_;
};

class ReturnInst : public Instruction {
public:
  // Return void.
  ReturnInst(Type *voidType, BasicBlock *parent);
  // Return value.
  ReturnInst(Type *voidType, Value *val, BasicBlock *parent);

  bool hasReturnValue() const { return getNumOperands() == 1; }
  Value *getReturnValue() const {
    return hasReturnValue() ? getOperand(0) : nullptr;
  }

  void print(std::ostream &os) const override;
};

class CallInst : public Instruction {
public:
  CallInst(Function *callee, const std::vector<Value *> &args,
           BasicBlock *parent, std::string name = "");

  Function *getCallee() const;

  void print(std::ostream &os) const override;
};

class PhiInst : public Instruction {
public:
  PhiInst(Type *type, BasicBlock *parent, std::string name = "");

  void addIncoming(Value *val, BasicBlock *bb);
  std::size_t getNumIncoming() const { return getNumOperands() / 2; }
  Value *getIncomingValue(std::size_t idx) const { return getOperand(idx * 2); }
  BasicBlock *getIncomingBlock(std::size_t idx) const;

  void print(std::ostream &os) const override;
};

} // namespace sysy

#endif // SYSY_IR_INSTRUCTION_H
