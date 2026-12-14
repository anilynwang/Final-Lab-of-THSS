#ifndef SYSY_BACKEND_MASMCODEGEN_H
#define SYSY_BACKEND_MASMCODEGEN_H

#include "ir/BasicBlock.h"
#include "ir/Constant.h"
#include "ir/Function.h"
#include "ir/Instruction.h"
#include "ir/Module.h"
#include "ir/Type.h"
#include "ir/Value.h"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sysy {

class MasmCodeGen {
public:
  void emit(const Module &module, std::ostream &os);

private:
  struct FrameLayout {
    int32_t frameSize = 0;
    std::unordered_map<const Value *, int32_t> offsets;
    std::unordered_set<const Instruction *> fusedICmps;
  };

  static std::size_t sizeOfType(const Type *type);
  static std::string masmSymbol(const std::string &irName);
  static std::string formatEbpMem(int32_t offset);
  static void flattenConstantI32(const Constant *c, std::vector<int32_t> &out);

  void emitHeader(const Module &module, std::ostream &os);
  void emitGlobals(const Module &module, std::ostream &os);
  void emitFunction(const Function &fn, std::size_t funcId, std::ostream &os);

  FrameLayout computeFrameLayout(const Function &fn);

  void emitLoadValue(const Value *val, const char *reg,
                     const FrameLayout &layout, std::ostream &os);
  void emitStoreSlot(const Value *val, const char *reg,
                     const FrameLayout &layout, std::ostream &os);

  void emitInstruction(
      const Instruction *inst, const BasicBlock *nextBlock,
      const FrameLayout &layout,
      const std::unordered_map<const BasicBlock *, std::string> &bbLabels,
      std::ostream &os);

  void emitBinary(const BinaryInst *inst, const FrameLayout &layout,
                  std::ostream &os);
  void emitICmp(const ICmpInst *inst, const FrameLayout &layout,
                std::ostream &os);
  void emitLoad(const LoadInst *inst, const FrameLayout &layout,
                std::ostream &os);
  void emitStore(const StoreInst *inst, const FrameLayout &layout,
                 std::ostream &os);
  void emitGEP(const GetElementPtrInst *inst, const FrameLayout &layout,
               std::ostream &os);
  void emitBranch(
      const BranchInst *inst, const BasicBlock *nextBlock,
      const FrameLayout &layout,
      const std::unordered_map<const BasicBlock *, std::string> &bbLabels,
      std::ostream &os);
  void emitCall(const CallInst *inst, const FrameLayout &layout,
                std::ostream &os);
};

} // namespace sysy

#endif // SYSY_BACKEND_MASMCODEGEN_H
