#ifndef SYSY_IR_MODULE_H
#define SYSY_IR_MODULE_H

#include "ir/Constant.h"
#include "ir/Function.h"
#include "ir/Type.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sysy {

class Module {
public:
  explicit Module(std::string name = "sysy_module");

  const std::string &getName() const { return name_; }

  // Type factory (interned and owned by Module).
  VoidType *getVoidType() { return voidType_.get(); }
  LabelType *getLabelType() { return labelType_.get(); }
  IntegerType *getInt1Type() { return int1Type_.get(); }
  IntegerType *getInt8Type() { return int8Type_.get(); }
  IntegerType *getInt32Type() { return int32Type_.get(); }
  PointerType *getPointerType(Type *elementType);
  ArrayType *getArrayType(Type *elementType, std::size_t numElements);
  FunctionType *getFunctionType(Type *returnType,
                                std::vector<Type *> paramTypes,
                                bool isVarArg = false);

  // Constant factory (owned by Module).
  ConstantInt *getInt1(bool value);
  ConstantInt *getInt8(int8_t value);
  ConstantInt *getInt32(int32_t value);
  ConstantZero *getConstantZero(Type *type);
  ConstantArray *getConstantArray(ArrayType *type,
                                  std::vector<Constant *> elements);
  ConstantString *getConstantString(const std::string &bytes);

  // Globals and functions.
  GlobalVariable *createGlobalVariable(Type *valueType, std::string name,
                                       Constant *initializer, bool isConst,
                                       bool isPrivate = false);
  Function *createFunction(FunctionType *funcType, std::string name,
                           bool isDeclaration = false);

  const std::vector<std::unique_ptr<GlobalVariable>> &getGlobals() const {
    return globals_;
  }
  const std::vector<std::unique_ptr<Function>> &getFunctions() const {
    return functions_;
  }

  void print(std::ostream &os) const;

private:
  std::string name_;

  std::unique_ptr<VoidType> voidType_;
  std::unique_ptr<LabelType> labelType_;
  std::unique_ptr<IntegerType> int1Type_;
  std::unique_ptr<IntegerType> int8Type_;
  std::unique_ptr<IntegerType> int32Type_;
  std::unordered_map<Type *, std::unique_ptr<PointerType>> pointerTypes_;
  std::map<std::pair<Type *, std::size_t>, std::unique_ptr<ArrayType>>
      arrayTypes_;
  std::vector<std::unique_ptr<FunctionType>> functionTypes_;

  std::unordered_map<int32_t, std::unique_ptr<ConstantInt>> int32Constants_;
  std::unique_ptr<ConstantInt> int1True_;
  std::unique_ptr<ConstantInt> int1False_;
  std::unordered_map<int8_t, std::unique_ptr<ConstantInt>> int8Constants_;
  std::vector<std::unique_ptr<Constant>> ownedConstants_;

  std::vector<std::unique_ptr<GlobalVariable>> globals_;
  std::vector<std::unique_ptr<Function>> functions_;
};

} // namespace sysy

#endif // SYSY_IR_MODULE_H
