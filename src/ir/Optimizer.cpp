#include "ir/Optimizer.h"

#include "ir/BasicBlock.h"
#include "ir/Constant.h"
#include "ir/Instruction.h"

#include <cstdint>
#include <limits>

namespace sysy {

namespace {

bool isPureInstruction(const Instruction *inst) {
  switch (inst->getOpcode()) {
  case Instruction::Opcode::Add:
  case Instruction::Opcode::Sub:
  case Instruction::Opcode::Mul:
  case Instruction::Opcode::SDiv:
  case Instruction::Opcode::SRem:
  case Instruction::Opcode::ICmp:
  case Instruction::Opcode::ZExt:
  case Instruction::Opcode::GetElementPtr:
    return true;
  default:
    return false;
  }
}

Value *tryFoldInstruction(Module &module, Instruction *inst) {
  if (auto *bin = dynamic_cast<BinaryInst *>(inst)) {
    Value *lhs = bin->getLHS();
    Value *rhs = bin->getRHS();
    auto *lhsC = dynamic_cast<ConstantInt *>(lhs);
    auto *rhsC = dynamic_cast<ConstantInt *>(rhs);

    if (lhsC && rhsC) {
      int32_t a = lhsC->getValue();
      int32_t b = rhsC->getValue();
      switch (bin->getOpcode()) {
      case Instruction::Opcode::Add:
        return module.getInt32(static_cast<int32_t>(static_cast<uint32_t>(a) +
                                                    static_cast<uint32_t>(b)));
      case Instruction::Opcode::Sub:
        return module.getInt32(static_cast<int32_t>(static_cast<uint32_t>(a) -
                                                    static_cast<uint32_t>(b)));
      case Instruction::Opcode::Mul:
        return module.getInt32(static_cast<int32_t>(static_cast<uint32_t>(a) *
                                                    static_cast<uint32_t>(b)));
      case Instruction::Opcode::SDiv:
        if (b != 0 && !(a == std::numeric_limits<int32_t>::min() && b == -1)) {
          return module.getInt32(a / b);
        }
        return nullptr;
      case Instruction::Opcode::SRem:
        if (b != 0 && !(a == std::numeric_limits<int32_t>::min() && b == -1)) {
          return module.getInt32(a % b);
        }
        return nullptr;
      default:
        return nullptr;
      }
    }

    // Algebraic identities.
    switch (bin->getOpcode()) {
    case Instruction::Opcode::Add:
      if (rhsC && rhsC->getValue() == 0) {
        return lhs;
      }
      if (lhsC && lhsC->getValue() == 0) {
        return rhs;
      }
      break;
    case Instruction::Opcode::Sub:
      if (rhsC && rhsC->getValue() == 0) {
        return lhs;
      }
      break;
    case Instruction::Opcode::Mul:
      if ((rhsC && rhsC->getValue() == 0) || (lhsC && lhsC->getValue() == 0)) {
        return module.getInt32(0);
      }
      if (rhsC && rhsC->getValue() == 1) {
        return lhs;
      }
      if (lhsC && lhsC->getValue() == 1) {
        return rhs;
      }
      break;
    case Instruction::Opcode::SDiv:
      if (rhsC && rhsC->getValue() == 1) {
        return lhs;
      }
      break;
    default:
      break;
    }
    return nullptr;
  }

  if (auto *cmp = dynamic_cast<ICmpInst *>(inst)) {
    auto *lhsC = dynamic_cast<ConstantInt *>(cmp->getLHS());
    auto *rhsC = dynamic_cast<ConstantInt *>(cmp->getRHS());
    if (!lhsC || !rhsC) {
      return nullptr;
    }
    int32_t a = lhsC->getValue();
    int32_t b = rhsC->getValue();
    bool res = false;
    switch (cmp->getPredicate()) {
    case ICmpInst::Predicate::EQ:
      res = (a == b);
      break;
    case ICmpInst::Predicate::NE:
      res = (a != b);
      break;
    case ICmpInst::Predicate::SLT:
      res = (a < b);
      break;
    case ICmpInst::Predicate::SGT:
      res = (a > b);
      break;
    case ICmpInst::Predicate::SLE:
      res = (a <= b);
      break;
    case ICmpInst::Predicate::SGE:
      res = (a >= b);
      break;
    }
    return module.getInt1(res);
  }

  if (auto *zext = dynamic_cast<ZExtInst *>(inst)) {
    if (auto *srcC = dynamic_cast<ConstantInt *>(zext->getSource())) {
      return module.getInt32(srcC->getValue() != 0 ? 1 : 0);
    }
  }

  return nullptr;
}

} // namespace

void Optimizer::run(Module &module) {
  for (const auto &fn : module.getFunctions()) {
    if (fn->isDeclaration()) {
      continue;
    }
    while (optimizeFunction(module, *fn)) {
    }
  }
}

bool Optimizer::optimizeFunction(Module &module, Function &fn) {
  bool changed = false;

  for (const auto &bb : fn.getBasicBlocks()) {
    const auto &insts = bb->getInstructions();
    for (const auto &instPtr : insts) {
      if (Value *folded = tryFoldInstruction(module, instPtr.get())) {
        if (folded != instPtr.get()) {
          instPtr->replaceAllUsesWith(folded);
          changed = true;
        }
      }
    }
  }

  // Dead instruction elimination for pure unused instructions.
  for (const auto &bb : fn.getBasicBlocks()) {
    if (bb->eraseDeadInstructions(isPureInstruction)) {
      changed = true;
    }
  }

  return changed;
}

} // namespace sysy
