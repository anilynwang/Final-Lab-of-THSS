#include "ir/Module.h"

namespace sysy {

Module::Module(std::string name)
    : name_(std::move(name)),
      voidType_(std::make_unique<VoidType>()),
      labelType_(std::make_unique<LabelType>()),
      int1Type_(std::make_unique<IntegerType>(1)),
      int8Type_(std::make_unique<IntegerType>(8)),
      int32Type_(std::make_unique<IntegerType>(32)),
      int1True_(std::make_unique<ConstantInt>(int1Type_.get(), 1)),
      int1False_(std::make_unique<ConstantInt>(int1Type_.get(), 0)) {}

PointerType *Module::getPointerType(Type *elementType) {
  auto it = pointerTypes_.find(elementType);
  if (it != pointerTypes_.end()) {
    return it->second.get();
  }
  auto ptr = std::make_unique<PointerType>(elementType);
  PointerType *raw = ptr.get();
  pointerTypes_.emplace(elementType, std::move(ptr));
  return raw;
}

ArrayType *Module::getArrayType(Type *elementType, std::size_t numElements) {
  auto key = std::make_pair(elementType, numElements);
  auto it = arrayTypes_.find(key);
  if (it != arrayTypes_.end()) {
    return it->second.get();
  }
  auto arr = std::make_unique<ArrayType>(elementType, numElements);
  ArrayType *raw = arr.get();
  arrayTypes_.emplace(key, std::move(arr));
  return raw;
}

FunctionType *Module::getFunctionType(Type *returnType,
                                      std::vector<Type *> paramTypes,
                                      bool isVarArg) {
  auto fn = std::make_unique<FunctionType>(returnType, std::move(paramTypes),
                                           isVarArg);
  FunctionType *raw = fn.get();
  functionTypes_.push_back(std::move(fn));
  return raw;
}

ConstantInt *Module::getInt1(bool value) {
  return value ? int1True_.get() : int1False_.get();
}

ConstantInt *Module::getInt8(int8_t value) {
  auto it = int8Constants_.find(value);
  if (it != int8Constants_.end()) {
    return it->second.get();
  }
  auto c = std::make_unique<ConstantInt>(int8Type_.get(), value);
  ConstantInt *raw = c.get();
  int8Constants_.emplace(value, std::move(c));
  return raw;
}

ConstantInt *Module::getInt32(int32_t value) {
  auto it = int32Constants_.find(value);
  if (it != int32Constants_.end()) {
    return it->second.get();
  }
  auto c = std::make_unique<ConstantInt>(int32Type_.get(), value);
  ConstantInt *raw = c.get();
  int32Constants_.emplace(value, std::move(c));
  return raw;
}

ConstantZero *Module::getConstantZero(Type *type) {
  auto c = std::make_unique<ConstantZero>(type);
  ConstantZero *raw = c.get();
  ownedConstants_.push_back(std::move(c));
  return raw;
}

ConstantArray *Module::getConstantArray(ArrayType *type,
                                        std::vector<Constant *> elements) {
  auto c = std::make_unique<ConstantArray>(type, std::move(elements));
  ConstantArray *raw = c.get();
  ownedConstants_.push_back(std::move(c));
  return raw;
}

ConstantString *Module::getConstantString(const std::string &bytes) {
  ArrayType *arrType = getArrayType(int8Type_.get(), bytes.size());
  auto c = std::make_unique<ConstantString>(arrType, bytes);
  ConstantString *raw = c.get();
  ownedConstants_.push_back(std::move(c));
  return raw;
}

GlobalVariable *Module::createGlobalVariable(Type *valueType, std::string name,
                                             Constant *initializer,
                                             bool isConst, bool isPrivate) {
  PointerType *ptrType = getPointerType(valueType);
  auto gv = std::make_unique<GlobalVariable>(ptrType, std::move(name),
                                             initializer, isConst, isPrivate);
  GlobalVariable *raw = gv.get();
  globals_.push_back(std::move(gv));
  return raw;
}

Function *Module::createFunction(FunctionType *funcType, std::string name,
                                 bool isDeclaration) {
  auto fn = std::make_unique<Function>(funcType, std::move(name), this,
                                       isDeclaration);
  Function *raw = fn.get();
  functions_.push_back(std::move(fn));
  return raw;
}

void Module::print(std::ostream &os) const {
  os << "; ModuleID = '" << name_ << "'\n";
  os << "source_filename = \"" << name_ << "\"\n";

  if (!globals_.empty()) {
    os << "\n";
    for (const auto &gv : globals_) {
      gv->print(os);
    }
  }

  bool printedDeclHeader = false;
  for (const auto &fn : functions_) {
    if (fn->isDeclaration() && fn->isUsed()) {
      if (!printedDeclHeader) {
        os << "\n";
        printedDeclHeader = true;
      }
      fn->print(os);
    }
  }

  for (const auto &fn : functions_) {
    if (!fn->isDeclaration()) {
      os << "\n";
      fn->print(os);
    }
  }
}

} // namespace sysy
