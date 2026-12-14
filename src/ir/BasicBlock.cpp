#include "ir/BasicBlock.h"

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
