#ifndef SYSY_IR_TYPE_H
#define SYSY_IR_TYPE_H

#include <cstddef>
#include <string>
#include <vector>

namespace sysy {

class Type {
public:
  enum class Kind {
    Void,
    Integer,
    Pointer,
    Array,
    Function,
    Label,
  };

  explicit Type(Kind kind) : kind_(kind) {}
  virtual ~Type() = default;

  Kind getKind() const { return kind_; }
  bool isVoid() const { return kind_ == Kind::Void; }
  bool isInteger() const { return kind_ == Kind::Integer; }
  bool isPointer() const { return kind_ == Kind::Pointer; }
  bool isArray() const { return kind_ == Kind::Array; }
  bool isFunction() const { return kind_ == Kind::Function; }
  bool isLabel() const { return kind_ == Kind::Label; }

  virtual std::string toString() const = 0;

private:
  Kind kind_;
};

class VoidType : public Type {
public:
  VoidType() : Type(Kind::Void) {}
  std::string toString() const override { return "void"; }
};

class LabelType : public Type {
public:
  LabelType() : Type(Kind::Label) {}
  std::string toString() const override { return "label"; }
};

class IntegerType : public Type {
public:
  explicit IntegerType(unsigned bitWidth)
      : Type(Kind::Integer), bitWidth_(bitWidth) {}

  unsigned getBitWidth() const { return bitWidth_; }
  std::string toString() const override {
    return "i" + std::to_string(bitWidth_);
  }

private:
  unsigned bitWidth_;
};

class PointerType : public Type {
public:
  explicit PointerType(Type *elementType)
      : Type(Kind::Pointer), elementType_(elementType) {}

  Type *getElementType() const { return elementType_; }
  std::string toString() const override {
    return elementType_->toString() + "*";
  }

private:
  Type *elementType_;
};

class ArrayType : public Type {
public:
  ArrayType(Type *elementType, std::size_t numElements)
      : Type(Kind::Array),
        elementType_(elementType),
        numElements_(numElements) {}

  Type *getElementType() const { return elementType_; }
  std::size_t getNumElements() const { return numElements_; }
  std::string toString() const override {
    return "[" + std::to_string(numElements_) + " x " +
           elementType_->toString() + "]";
  }

private:
  Type *elementType_;
  std::size_t numElements_;
};

class FunctionType : public Type {
public:
  FunctionType(Type *returnType, std::vector<Type *> paramTypes,
               bool isVarArg = false)
      : Type(Kind::Function),
        returnType_(returnType),
        paramTypes_(std::move(paramTypes)),
        isVarArg_(isVarArg) {}

  Type *getReturnType() const { return returnType_; }
  const std::vector<Type *> &getParamTypes() const { return paramTypes_; }
  bool isVarArg() const { return isVarArg_; }

  std::string toString() const override;

private:
  Type *returnType_;
  std::vector<Type *> paramTypes_;
  bool isVarArg_;
};

} // namespace sysy

#endif // SYSY_IR_TYPE_H
