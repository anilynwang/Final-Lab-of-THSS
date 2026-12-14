#include "backend/MasmCodeGen.h"

#include <algorithm>
#include <cassert>
#include <stdexcept>

namespace sysy {

namespace {

const char *setccMnemonic(ICmpInst::Predicate pred) {
  switch (pred) {
  case ICmpInst::Predicate::EQ:
    return "sete";
  case ICmpInst::Predicate::NE:
    return "setne";
  case ICmpInst::Predicate::SLT:
    return "setl";
  case ICmpInst::Predicate::SGT:
    return "setg";
  case ICmpInst::Predicate::SLE:
    return "setle";
  case ICmpInst::Predicate::SGE:
    return "setge";
  }
  return "sete";
}

const char *jccMnemonic(ICmpInst::Predicate pred) {
  switch (pred) {
  case ICmpInst::Predicate::EQ:
    return "je";
  case ICmpInst::Predicate::NE:
    return "jne";
  case ICmpInst::Predicate::SLT:
    return "jl";
  case ICmpInst::Predicate::SGT:
    return "jg";
  case ICmpInst::Predicate::SLE:
    return "jle";
  case ICmpInst::Predicate::SGE:
    return "jge";
  }
  return "je";
}

ICmpInst::Predicate invertPredicate(ICmpInst::Predicate pred) {
  switch (pred) {
  case ICmpInst::Predicate::EQ:
    return ICmpInst::Predicate::NE;
  case ICmpInst::Predicate::NE:
    return ICmpInst::Predicate::EQ;
  case ICmpInst::Predicate::SLT:
    return ICmpInst::Predicate::SGE;
  case ICmpInst::Predicate::SGT:
    return ICmpInst::Predicate::SLE;
  case ICmpInst::Predicate::SLE:
    return ICmpInst::Predicate::SGT;
  case ICmpInst::Predicate::SGE:
    return ICmpInst::Predicate::SLT;
  }
  return ICmpInst::Predicate::NE;
}

std::size_t alignUp(std::size_t value, std::size_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

} // namespace

std::size_t MasmCodeGen::sizeOfType(const Type *type) {
  switch (type->getKind()) {
  case Type::Kind::Void:
  case Type::Kind::Label:
  case Type::Kind::Function:
    return 0;
  case Type::Kind::Integer: {
    unsigned bits = static_cast<const IntegerType *>(type)->getBitWidth();
    if (bits == 8) {
      return 1;
    }
    return 4;
  }
  case Type::Kind::Pointer:
    return 4;
  case Type::Kind::Array: {
    const auto *arr = static_cast<const ArrayType *>(type);
    return arr->getNumElements() * sizeOfType(arr->getElementType());
  }
  }
  return 4;
}

std::string MasmCodeGen::masmSymbol(const std::string &irName) {
  std::string out = "_";
  out.reserve(irName.size() + 1);
  for (char ch : irName) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '_') {
      out.push_back(ch);
    } else {
      out.push_back('_');
    }
  }
  return out;
}

std::string MasmCodeGen::formatEbpMem(int32_t offset) {
  if (offset == 0) {
    return "[ebp]";
  }
  if (offset > 0) {
    return "[ebp+" + std::to_string(offset) + "]";
  }
  return "[ebp-" + std::to_string(-offset) + "]";
}

void MasmCodeGen::flattenConstantI32(const Constant *c,
                                     std::vector<int32_t> &out) {
  if (const auto *ci = dynamic_cast<const ConstantInt *>(c)) {
    out.push_back(ci->getValue());
    return;
  }
  if (dynamic_cast<const ConstantZero *>(c) != nullptr) {
    std::size_t count = sizeOfType(c->getType()) / 4;
    out.insert(out.end(), count, 0);
    return;
  }
  if (const auto *arr = dynamic_cast<const ConstantArray *>(c)) {
    for (const Constant *elem : arr->getElements()) {
      flattenConstantI32(elem, out);
    }
    return;
  }
  throw std::runtime_error("Unsupported global constant initializer in MASM");
}

void MasmCodeGen::emit(const Module &module, std::ostream &os) {
  emitHeader(module, os);
  emitGlobals(module, os);

  os << "\n.code\n";
  std::size_t funcId = 0;
  for (const auto &fn : module.getFunctions()) {
    if (!fn->isDeclaration()) {
      os << "\n";
      emitFunction(*fn, funcId++, os);
    }
  }

  os << "\nEND\n";
}

void MasmCodeGen::emitHeader(const Module &module, std::ostream &os) {
  os << ".686p\n";
  os << ".model flat\n";
  os << "option casemap:none\n\n";

  bool hasExtern = false;
  for (const auto &fn : module.getFunctions()) {
    if (fn->isDeclaration() && fn->isUsed()) {
      os << "EXTERN " << masmSymbol(fn->getName()) << ":PROC\n";
      hasExtern = true;
    }
  }
  if (hasExtern) {
    os << "\n";
  }

  for (const auto &fn : module.getFunctions()) {
    if (!fn->isDeclaration()) {
      os << "PUBLIC " << masmSymbol(fn->getName()) << "\n";
    }
  }
}

void MasmCodeGen::emitGlobals(const Module &module, std::ostream &os) {
  std::vector<const GlobalVariable *> dataGlobals;
  std::vector<const GlobalVariable *> bssGlobals;

  for (const auto &gv : module.getGlobals()) {
    const Constant *init = gv->getInitializer();
    if (!init || init->isZeroValue()) {
      bssGlobals.push_back(gv.get());
    } else {
      dataGlobals.push_back(gv.get());
    }
  }

  if (!dataGlobals.empty()) {
    os << "\n.data\n";
    for (const GlobalVariable *gv : dataGlobals) {
      const Constant *init = gv->getInitializer();
      std::string sym = masmSymbol(gv->getName());
      if (const auto *strConst = dynamic_cast<const ConstantString *>(init)) {
        os << "ALIGN 1\n";
        os << sym << " LABEL BYTE\n";
        const std::string &bytes = strConst->getBytes();
        for (std::size_t i = 0; i < bytes.size(); i += 16) {
          os << "  DB ";
          std::size_t end = std::min(i + 16, bytes.size());
          for (std::size_t j = i; j < end; ++j) {
            if (j > i) {
              os << ", ";
            }
            os << static_cast<unsigned>(static_cast<unsigned char>(bytes[j]));
          }
          os << "\n";
        }
        continue;
      }

      os << "ALIGN 4\n";
      if (!gv->getValueType()->isArray()) {
        const auto *ci = static_cast<const ConstantInt *>(init);
        os << sym << " DD " << ci->getValue() << "\n";
        continue;
      }

      std::vector<int32_t> values;
      flattenConstantI32(init, values);
      os << sym << " LABEL DWORD\n";
      std::size_t i = 0;
      while (i < values.size()) {
        // Compress runs of 4 or more zeros using DUP(0).
        if (values[i] == 0) {
          std::size_t runEnd = i;
          while (runEnd < values.size() && values[runEnd] == 0) {
            ++runEnd;
          }
          if (runEnd - i >= 4) {
            os << "  DD " << (runEnd - i) << " DUP(0)\n";
            i = runEnd;
            continue;
          }
        }
        os << "  DD ";
        std::size_t count = 0;
        while (i < values.size() && count < 16) {
          if (values[i] == 0) {
            std::size_t z = i;
            while (z < values.size() && values[z] == 0) {
              ++z;
            }
            if (z - i >= 4) {
              break;
            }
          }
          if (count > 0) {
            os << ", ";
          }
          os << values[i++];
          ++count;
        }
        os << "\n";
      }
    }
  }

  if (!bssGlobals.empty()) {
    os << "\n.data?\n";
    for (const GlobalVariable *gv : bssGlobals) {
      std::string sym = masmSymbol(gv->getName());
      std::size_t totalBytes = sizeOfType(gv->getValueType());
      std::size_t dwords = std::max<std::size_t>(1, alignUp(totalBytes, 4) / 4);
      os << "ALIGN 4\n";
      if (dwords == 1) {
        os << sym << " DD ?\n";
      } else {
        os << sym << " DD " << dwords << " DUP(?)\n";
      }
    }
  }
}

MasmCodeGen::FrameLayout MasmCodeGen::computeFrameLayout(const Function &fn) {
  FrameLayout layout;

  // Arguments sit at [ebp + 8], [ebp + 12], ...
  const auto &args = fn.getArguments();
  for (std::size_t i = 0; i < args.size(); ++i) {
    layout.offsets[args[i].get()] = static_cast<int32_t>(8 + 4 * i);
  }

  // Detect ICmp instructions that can be fused with the immediately following
  // conditional BranchInst in the same block.
  for (const auto &bb : fn.getBasicBlocks()) {
    const auto &insts = bb->getInstructions();
    if (insts.size() >= 2) {
      const Instruction *last = insts.back().get();
      const Instruction *prev = insts[insts.size() - 2].get();
      if (const auto *br = dynamic_cast<const BranchInst *>(last)) {
        if (br->isConditional() && br->getCondition() == prev &&
            prev->getOpcode() == Instruction::Opcode::ICmp &&
            prev->getUses().size() == 1) {
          layout.fusedICmps.insert(prev);
        }
      }
    }
  }

  std::size_t currentStack = 0;

  // 1. Allocate stack space for AllocaInsts first.
  for (const auto &bb : fn.getBasicBlocks()) {
    for (const auto &instPtr : bb->getInstructions()) {
      if (const auto *allocaInst =
              dynamic_cast<const AllocaInst *>(instPtr.get())) {
        std::size_t bytes = std::max<std::size_t>(
            4, alignUp(sizeOfType(allocaInst->getAllocatedType()), 4));
        currentStack += bytes;
        layout.offsets[allocaInst] = -static_cast<int32_t>(currentStack);
      }
    }
  }

  // 2. Allocate stack slots for non-alloca value-producing instructions.
  //    Instructions whose uses all stay within their defining BasicBlock
  //    share a reusable pool of 4-byte temporary slots.
  std::vector<int32_t> tempPoolOffsets;

  for (const auto &bb : fn.getBasicBlocks()) {
    const auto &insts = bb->getInstructions();
    std::unordered_map<const Instruction *, std::size_t> posInBlock;
    for (std::size_t i = 0; i < insts.size(); ++i) {
      posInBlock[insts[i].get()] = i;
    }

    // Track when each pooled slot becomes free within this block.
    std::vector<int> slotFreeAfter(tempPoolOffsets.size(), -1);

    for (std::size_t i = 0; i < insts.size(); ++i) {
      const Instruction *inst = insts[i].get();
      if (!inst->hasResult() ||
          inst->getOpcode() == Instruction::Opcode::Alloca ||
          layout.fusedICmps.count(inst) > 0) {
        continue;
      }

      // Check whether all uses are strictly inside this BasicBlock.
      bool localOnly = true;
      int lastUsePos = static_cast<int>(i);
      for (const Use *use : inst->getUses()) {
        const auto *userInst =
            dynamic_cast<const Instruction *>(use->getUser());
        if (!userInst || userInst->getParent() != bb.get()) {
          localOnly = false;
          break;
        }
        auto it = posInBlock.find(userInst);
        if (it == posInBlock.end()) {
          localOnly = false;
          break;
        }
        lastUsePos = std::max(lastUsePos, static_cast<int>(it->second));
      }

      if (!localOnly) {
        currentStack += 4;
        layout.offsets[inst] = -static_cast<int32_t>(currentStack);
        continue;
      }

      // Find an available slot in tempPoolOffsets whose previous occupant died
      // strictly before this instruction.
      int chosenPoolIdx = -1;
      for (std::size_t p = 0; p < tempPoolOffsets.size(); ++p) {
        if (slotFreeAfter[p] < static_cast<int>(i)) {
          chosenPoolIdx = static_cast<int>(p);
          break;
        }
      }
      if (chosenPoolIdx < 0) {
        currentStack += 4;
        tempPoolOffsets.push_back(-static_cast<int32_t>(currentStack));
        slotFreeAfter.push_back(-1);
        chosenPoolIdx = static_cast<int>(tempPoolOffsets.size() - 1);
      }
      layout.offsets[inst] =
          tempPoolOffsets[static_cast<std::size_t>(chosenPoolIdx)];
      slotFreeAfter[static_cast<std::size_t>(chosenPoolIdx)] = lastUsePos;
    }
  }

  layout.frameSize = static_cast<int32_t>(alignUp(currentStack, 16));
  return layout;
}

void MasmCodeGen::emitFunction(const Function &fn, std::size_t funcId,
                               std::ostream &os) {
  FrameLayout layout = computeFrameLayout(fn);

  const auto &blocks = fn.getBasicBlocks();
  std::unordered_map<const BasicBlock *, std::string> bbLabels;
  for (std::size_t i = 0; i < blocks.size(); ++i) {
    bbLabels[blocks[i].get()] =
        "L_f" + std::to_string(funcId) + "_b" + std::to_string(i);
  }

  os << masmSymbol(fn.getName()) << ":\n";
  os << "  push ebp\n";
  os << "  mov ebp, esp\n";
  if (layout.frameSize > 0) {
    os << "  sub esp, " << layout.frameSize << "\n";
  }

  for (std::size_t i = 0; i < blocks.size(); ++i) {
    const BasicBlock *bb = blocks[i].get();
    const BasicBlock *nextBlock =
        (i + 1 < blocks.size()) ? blocks[i + 1].get() : nullptr;
    if (i > 0) {
      os << bbLabels[bb] << ":\n";
    }
    for (const auto &instPtr : bb->getInstructions()) {
      emitInstruction(instPtr.get(), nextBlock, layout, bbLabels, os);
    }
  }
}

void MasmCodeGen::emitLoadValue(const Value *val, const char *reg,
                                const FrameLayout &layout, std::ostream &os) {
  if (const auto *ci = dynamic_cast<const ConstantInt *>(val)) {
    os << "  mov " << reg << ", " << ci->getValue() << "\n";
    return;
  }
  if (const auto *gv = dynamic_cast<const GlobalVariable *>(val)) {
    os << "  mov " << reg << ", OFFSET " << masmSymbol(gv->getName()) << "\n";
    return;
  }
  auto it = layout.offsets.find(val);
  assert(it != layout.offsets.end());
  if (dynamic_cast<const AllocaInst *>(val) != nullptr) {
    os << "  lea " << reg << ", " << formatEbpMem(it->second) << "\n";
  } else {
    os << "  mov " << reg << ", DWORD PTR " << formatEbpMem(it->second) << "\n";
  }
}

void MasmCodeGen::emitStoreSlot(const Value *val, const char *reg,
                                const FrameLayout &layout, std::ostream &os) {
  auto it = layout.offsets.find(val);
  assert(it != layout.offsets.end());
  os << "  mov DWORD PTR " << formatEbpMem(it->second) << ", " << reg << "\n";
}

void MasmCodeGen::emitInstruction(
    const Instruction *inst, const BasicBlock *nextBlock,
    const FrameLayout &layout,
    const std::unordered_map<const BasicBlock *, std::string> &bbLabels,
    std::ostream &os) {
  switch (inst->getOpcode()) {
  case Instruction::Opcode::Alloca:
    // Stack space already reserved in function prologue.
    return;
  case Instruction::Opcode::Add:
  case Instruction::Opcode::Sub:
  case Instruction::Opcode::Mul:
  case Instruction::Opcode::SDiv:
  case Instruction::Opcode::SRem:
    emitBinary(static_cast<const BinaryInst *>(inst), layout, os);
    return;
  case Instruction::Opcode::ICmp:
    if (layout.fusedICmps.count(inst) == 0) {
      emitICmp(static_cast<const ICmpInst *>(inst), layout, os);
    }
    return;
  case Instruction::Opcode::Load:
    emitLoad(static_cast<const LoadInst *>(inst), layout, os);
    return;
  case Instruction::Opcode::Store:
    emitStore(static_cast<const StoreInst *>(inst), layout, os);
    return;
  case Instruction::Opcode::GetElementPtr:
    emitGEP(static_cast<const GetElementPtrInst *>(inst), layout, os);
    return;
  case Instruction::Opcode::ZExt: {
    const auto *zext = static_cast<const ZExtInst *>(inst);
    emitLoadValue(zext->getSource(), "eax", layout, os);
    emitStoreSlot(zext, "eax", layout, os);
    return;
  }
  case Instruction::Opcode::Br:
    emitBranch(static_cast<const BranchInst *>(inst), nextBlock, layout,
               bbLabels, os);
    return;
  case Instruction::Opcode::Ret: {
    const auto *ret = static_cast<const ReturnInst *>(inst);
    if (ret->hasReturnValue()) {
      emitLoadValue(ret->getReturnValue(), "eax", layout, os);
    }
    os << "  mov esp, ebp\n";
    os << "  pop ebp\n";
    os << "  ret\n";
    return;
  }
  case Instruction::Opcode::Call:
    emitCall(static_cast<const CallInst *>(inst), layout, os);
    return;
  case Instruction::Opcode::Phi:
    throw std::runtime_error("PhiInst is not supported in MASM backend");
  }
}

void MasmCodeGen::emitBinary(const BinaryInst *inst, const FrameLayout &layout,
                             std::ostream &os) {
  const Value *lhs = inst->getLHS();
  const Value *rhs = inst->getRHS();
  const auto *rhsConst = dynamic_cast<const ConstantInt *>(rhs);

  emitLoadValue(lhs, "eax", layout, os);
  switch (inst->getOpcode()) {
  case Instruction::Opcode::Add:
    if (rhsConst) {
      os << "  add eax, " << rhsConst->getValue() << "\n";
    } else {
      emitLoadValue(rhs, "ecx", layout, os);
      os << "  add eax, ecx\n";
    }
    emitStoreSlot(inst, "eax", layout, os);
    return;
  case Instruction::Opcode::Sub:
    if (rhsConst) {
      os << "  sub eax, " << rhsConst->getValue() << "\n";
    } else {
      emitLoadValue(rhs, "ecx", layout, os);
      os << "  sub eax, ecx\n";
    }
    emitStoreSlot(inst, "eax", layout, os);
    return;
  case Instruction::Opcode::Mul:
    if (rhsConst) {
      os << "  imul eax, eax, " << rhsConst->getValue() << "\n";
    } else {
      emitLoadValue(rhs, "ecx", layout, os);
      os << "  imul eax, ecx\n";
    }
    emitStoreSlot(inst, "eax", layout, os);
    return;
  case Instruction::Opcode::SDiv:
    emitLoadValue(rhs, "ecx", layout, os);
    os << "  cdq\n";
    os << "  idiv ecx\n";
    emitStoreSlot(inst, "eax", layout, os);
    return;
  case Instruction::Opcode::SRem:
    emitLoadValue(rhs, "ecx", layout, os);
    os << "  cdq\n";
    os << "  idiv ecx\n";
    emitStoreSlot(inst, "edx", layout, os);
    return;
  default:
    assert(false);
  }
}

void MasmCodeGen::emitICmp(const ICmpInst *inst, const FrameLayout &layout,
                           std::ostream &os) {
  emitLoadValue(inst->getLHS(), "eax", layout, os);
  if (const auto *rhsConst =
          dynamic_cast<const ConstantInt *>(inst->getRHS())) {
    os << "  cmp eax, " << rhsConst->getValue() << "\n";
  } else {
    emitLoadValue(inst->getRHS(), "ecx", layout, os);
    os << "  cmp eax, ecx\n";
  }
  os << "  " << setccMnemonic(inst->getPredicate()) << " al\n";
  os << "  movzx eax, al\n";
  emitStoreSlot(inst, "eax", layout, os);
}

void MasmCodeGen::emitLoad(const LoadInst *inst, const FrameLayout &layout,
                           std::ostream &os) {
  const Value *ptr = inst->getPointer();
  std::size_t bytes = sizeOfType(inst->getType());

  if (const auto *allocaInst = dynamic_cast<const AllocaInst *>(ptr)) {
    auto it = layout.offsets.find(allocaInst);
    assert(it != layout.offsets.end());
    if (bytes == 1) {
      os << "  movzx eax, BYTE PTR " << formatEbpMem(it->second) << "\n";
    } else {
      os << "  mov eax, DWORD PTR " << formatEbpMem(it->second) << "\n";
    }
  } else if (const auto *gv = dynamic_cast<const GlobalVariable *>(ptr)) {
    std::string sym = masmSymbol(gv->getName());
    if (bytes == 1) {
      os << "  movzx eax, BYTE PTR [" << sym << "]\n";
    } else {
      os << "  mov eax, DWORD PTR [" << sym << "]\n";
    }
  } else {
    emitLoadValue(ptr, "ecx", layout, os);
    if (bytes == 1) {
      os << "  movzx eax, BYTE PTR [ecx]\n";
    } else {
      os << "  mov eax, DWORD PTR [ecx]\n";
    }
  }

  emitStoreSlot(inst, "eax", layout, os);
}

void MasmCodeGen::emitStore(const StoreInst *inst, const FrameLayout &layout,
                            std::ostream &os) {
  const Value *val = inst->getValue();
  const Value *ptr = inst->getPointer();
  std::size_t bytes = sizeOfType(val->getType());

  emitLoadValue(val, "eax", layout, os);
  if (const auto *allocaInst = dynamic_cast<const AllocaInst *>(ptr)) {
    auto it = layout.offsets.find(allocaInst);
    assert(it != layout.offsets.end());
    if (bytes == 1) {
      os << "  mov BYTE PTR " << formatEbpMem(it->second) << ", al\n";
    } else {
      os << "  mov DWORD PTR " << formatEbpMem(it->second) << ", eax\n";
    }
  } else if (const auto *gv = dynamic_cast<const GlobalVariable *>(ptr)) {
    std::string sym = masmSymbol(gv->getName());
    if (bytes == 1) {
      os << "  mov BYTE PTR [" << sym << "], al\n";
    } else {
      os << "  mov DWORD PTR [" << sym << "], eax\n";
    }
  } else {
    emitLoadValue(ptr, "ecx", layout, os);
    if (bytes == 1) {
      os << "  mov BYTE PTR [ecx], al\n";
    } else {
      os << "  mov DWORD PTR [ecx], eax\n";
    }
  }
}

void MasmCodeGen::emitGEP(const GetElementPtrInst *inst,
                          const FrameLayout &layout, std::ostream &os) {
  const Value *ptr = inst->getPointer();
  assert(ptr->getType()->isPointer());
  const Type *curType =
      static_cast<const PointerType *>(ptr->getType())->getElementType();

  int32_t constByteOffset = 0;
  std::vector<std::pair<const Value *, int32_t>> dynamicTerms;

  for (std::size_t i = 1; i < inst->getNumOperands(); ++i) {
    if (i > 1) {
      assert(curType->isArray());
      curType = static_cast<const ArrayType *>(curType)->getElementType();
    }
    int32_t stride = static_cast<int32_t>(sizeOfType(curType));
    const Value *idxVal = inst->getOperand(i);
    if (const auto *ci = dynamic_cast<const ConstantInt *>(idxVal)) {
      constByteOffset +=
          static_cast<int32_t>(static_cast<uint32_t>(ci->getValue()) *
                               static_cast<uint32_t>(stride));
    } else if (stride != 0) {
      dynamicTerms.emplace_back(idxVal, stride);
    }
  }

  if (const auto *allocaInst = dynamic_cast<const AllocaInst *>(ptr)) {
    auto it = layout.offsets.find(allocaInst);
    assert(it != layout.offsets.end());
    int32_t combined = it->second + constByteOffset;
    if (combined == 0) {
      os << "  mov eax, ebp\n";
    } else {
      os << "  lea eax, " << formatEbpMem(combined) << "\n";
    }
  } else if (const auto *gv = dynamic_cast<const GlobalVariable *>(ptr)) {
    os << "  mov eax, OFFSET " << masmSymbol(gv->getName()) << "\n";
    if (constByteOffset != 0) {
      os << "  add eax, " << constByteOffset << "\n";
    }
  } else {
    emitLoadValue(ptr, "eax", layout, os);
    if (constByteOffset != 0) {
      os << "  add eax, " << constByteOffset << "\n";
    }
  }

  for (const auto &term : dynamicTerms) {
    emitLoadValue(term.first, "ecx", layout, os);
    int32_t stride = term.second;
    if (stride == 1) {
      os << "  add eax, ecx\n";
    } else if (stride == 2 || stride == 4 || stride == 8) {
      os << "  lea eax, [eax + ecx*" << stride << "]\n";
    } else {
      os << "  imul ecx, ecx, " << stride << "\n";
      os << "  add eax, ecx\n";
    }
  }

  emitStoreSlot(inst, "eax", layout, os);
}

void MasmCodeGen::emitBranch(
    const BranchInst *inst, const BasicBlock *nextBlock,
    const FrameLayout &layout,
    const std::unordered_map<const BasicBlock *, std::string> &bbLabels,
    std::ostream &os) {
  if (!inst->isConditional()) {
    const BasicBlock *target = inst->getUncondTarget();
    if (target != nextBlock) {
      os << "  jmp " << bbLabels.at(target) << "\n";
    }
    return;
  }

  const Value *cond = inst->getCondition();
  const BasicBlock *trueBB = inst->getTrueTarget();
  const BasicBlock *falseBB = inst->getFalseTarget();

  if (const auto *ci = dynamic_cast<const ConstantInt *>(cond)) {
    const BasicBlock *target = (ci->getValue() != 0) ? trueBB : falseBB;
    if (target != nextBlock) {
      os << "  jmp " << bbLabels.at(target) << "\n";
    }
    return;
  }

  if (const auto *cmp = dynamic_cast<const ICmpInst *>(cond)) {
    if (layout.fusedICmps.count(cmp) > 0) {
      emitLoadValue(cmp->getLHS(), "eax", layout, os);
      if (const auto *rhsConst =
              dynamic_cast<const ConstantInt *>(cmp->getRHS())) {
        os << "  cmp eax, " << rhsConst->getValue() << "\n";
      } else {
        emitLoadValue(cmp->getRHS(), "ecx", layout, os);
        os << "  cmp eax, ecx\n";
      }
      if (falseBB == nextBlock) {
        os << "  " << jccMnemonic(cmp->getPredicate()) << " "
           << bbLabels.at(trueBB) << "\n";
      } else if (trueBB == nextBlock) {
        os << "  " << jccMnemonic(invertPredicate(cmp->getPredicate())) << " "
           << bbLabels.at(falseBB) << "\n";
      } else {
        os << "  " << jccMnemonic(cmp->getPredicate()) << " "
           << bbLabels.at(trueBB) << "\n";
        os << "  jmp " << bbLabels.at(falseBB) << "\n";
      }
      return;
    }
  }

  emitLoadValue(cond, "eax", layout, os);
  os << "  test eax, eax\n";
  if (falseBB == nextBlock) {
    os << "  jne " << bbLabels.at(trueBB) << "\n";
  } else if (trueBB == nextBlock) {
    os << "  je " << bbLabels.at(falseBB) << "\n";
  } else {
    os << "  jne " << bbLabels.at(trueBB) << "\n";
    os << "  jmp " << bbLabels.at(falseBB) << "\n";
  }
}

void MasmCodeGen::emitCall(const CallInst *inst, const FrameLayout &layout,
                           std::ostream &os) {
  std::size_t numArgs = inst->getNumOperands() - 1;
  for (std::size_t i = numArgs; i > 0; --i) {
    const Value *arg = inst->getOperand(i);
    if (const auto *ci = dynamic_cast<const ConstantInt *>(arg)) {
      os << "  push " << ci->getValue() << "\n";
    } else if (const auto *gv = dynamic_cast<const GlobalVariable *>(arg)) {
      os << "  push OFFSET " << masmSymbol(gv->getName()) << "\n";
    } else if (const auto *allocaInst = dynamic_cast<const AllocaInst *>(arg)) {
      auto it = layout.offsets.find(allocaInst);
      assert(it != layout.offsets.end());
      os << "  lea eax, " << formatEbpMem(it->second) << "\n";
      os << "  push eax\n";
    } else {
      auto it = layout.offsets.find(arg);
      assert(it != layout.offsets.end());
      os << "  push DWORD PTR " << formatEbpMem(it->second) << "\n";
    }
  }

  os << "  call " << masmSymbol(inst->getCallee()->getName()) << "\n";
  if (numArgs > 0) {
    os << "  add esp, " << (4 * numArgs) << "\n";
  }
  if (inst->hasResult()) {
    emitStoreSlot(inst, "eax", layout, os);
  }
}

} // namespace sysy
