#include "ir/BasicBlock.h"

#include <algorithm>

namespace sysy {

BasicBlock::BasicBlock(Type *labelType, std::string name, Function *parent)
    : Value(labelType, std::move(name)), parent_(parent) {}

Instruction *BasicBlock::appendInstruction(std::unique_ptr<Instruction> inst) {
  Instruction *raw = inst.get();
  raw->setParent(this);
  instructions_.push_back(std::move(inst));
  return raw;
}

Instruction *BasicBlock::insertAlloca(std::unique_ptr<Instruction> inst) {
  Instruction *raw = inst.get();
  raw->setParent(this);
  auto it = instructions_.begin();
  while (it != instructions_.end() &&
         (*it)->getOpcode() == Instruction::Opcode::Alloca) {
    ++it;
  }
  instructions_.insert(it, std::move(inst));
  return raw;
}

bool BasicBlock::eraseDeadInstructions(
    const std::function<bool(const Instruction *)> &isPure) {
  bool erased = false;
  // Walk backwards so deleting an instruction can make its operands dead too.
  for (std::size_t i = instructions_.size(); i > 0; --i) {
    Instruction *inst = instructions_[i - 1].get();
    if (isPure(inst) && inst->getUses().empty()) {
      instructions_.erase(instructions_.begin() +
                          static_cast<std::ptrdiff_t>(i - 1));
      erased = true;
    }
  }
  return erased;
}

std::vector<BasicBlock *> BasicBlock::getSuccessors() const {
  std::vector<BasicBlock *> succs;
  Instruction *term = getTerminator();
  if (!term || term->getOpcode() != Instruction::Opcode::Br) {
    return succs;
  }
  auto *br = static_cast<BranchInst *>(term);
  if (br->isConditional()) {
    succs.push_back(br->getTrueTarget());
    succs.push_back(br->getFalseTarget());
  } else {
    succs.push_back(br->getUncondTarget());
  }
  return succs;
}

void BasicBlock::print(std::ostream &os) const {
  os << getName() << ":\n";
  for (const auto &inst : instructions_) {
    inst->print(os);
  }
}

} // namespace sysy
