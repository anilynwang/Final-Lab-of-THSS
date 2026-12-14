#ifndef SYSY_IR_BASICBLOCK_H
#define SYSY_IR_BASICBLOCK_H

#include "ir/Instruction.h"
#include "ir/Value.h"

#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace sysy {

class Function;

class BasicBlock : public Value {
public:
  BasicBlock(Type *labelType, std::string name, Function *parent);
  ~BasicBlock() override = default;

  Function *getParent() const { return parent_; }
  const std::vector<std::unique_ptr<Instruction>> &getInstructions() const {
    return instructions_;
  }

  Instruction *appendInstruction(std::unique_ptr<Instruction> inst);
  Instruction *insertAlloca(std::unique_ptr<Instruction> inst);
  bool
  eraseDeadInstructions(const std::function<bool(const Instruction *)> &isPure);

  bool empty() const { return instructions_.empty(); }
  bool hasTerminator() const {
    return !instructions_.empty() && instructions_.back()->isTerminator();
  }
  Instruction *getTerminator() const {
    return hasTerminator() ? instructions_.back().get() : nullptr;
  }

  std::vector<BasicBlock *> getSuccessors() const;

  void print(std::ostream &os) const;

private:
  Function *parent_;
  std::vector<std::unique_ptr<Instruction>> instructions_;
};

} // namespace sysy

#endif // SYSY_IR_BASICBLOCK_H
