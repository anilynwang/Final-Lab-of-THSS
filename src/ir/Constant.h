#ifndef SYSY_IR_CONSTANT_H
#define SYSY_IR_CONSTANT_H

#include "ir/Type.h"
#include "ir/Value.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace sysy {

class Constant : public Value {
public:
  Constant(Type *type, std::string name = "") : Value(type, std::move(name)) {}
  ~Constant() override = default;

  virtual bool isZeroValue() const { return false; }
};

class ConstantInt : public Constant {
public:
  ConstantInt(IntegerType *type, int32_t value)
      : Constant(type), value_(value) {}

  int32_t getValue() const { return value_; }
  bool isZeroValue() const override { return value_ == 0; }
  std::string getRef() const override {
    if (static_cast<const IntegerType *>(getType())->getBitWidth() == 1) {
      return value_ != 0 ? "true" : "false";
    }
    return std::to_string(value_);
  }

private:
  int32_t value_;
};

class ConstantZero : public Constant {
public:
  explicit ConstantZero(Type *type) : Constant(type) {}

  bool isZeroValue() const override { return true; }
  std::string getRef() const override;
};

class ConstantArray : public Constant {
public:
  ConstantArray(ArrayType *type, std::vector<Constant *> elements);

  const std::vector<Constant *> &getElements() const { return elements_; }
  bool isZeroValue() const override { return allZero_; }
  std::string getRef() const override;

private:
  std::vector<Constant *> elements_;
  bool allZero_ = true;
};

class ConstantString : public Constant {
public:
  ConstantString(ArrayType *type, std::string bytes)
      : Constant(type), bytes_(std::move(bytes)) {}

  const std::string &getBytes() const { return bytes_; }
  std::string getRef() const override;

private:
  std::string bytes_;
};

class GlobalVariable : public Constant {
public:
  GlobalVariable(PointerType *ptrType, std::string name, Constant *initializer,
                 bool isConst, bool isPrivate = false)
      : Constant(ptrType, std::move(name)),
        initializer_(initializer),
        isConst_(isConst),
        isPrivate_(isPrivate) {}

  Type *getValueType() const {
    return static_cast<PointerType *>(getType())->getElementType();
  }
  Constant *getInitializer() const { return initializer_; }
  bool isConst() const { return isConst_; }
  bool isPrivate() const { return isPrivate_; }

  std::string getRef() const override { return "@" + getName(); }
  void print(std::ostream &os) const;

private:
  Constant *initializer_;
  bool isConst_;
  bool isPrivate_;
};

} // namespace sysy

#endif // SYSY_IR_CONSTANT_H
