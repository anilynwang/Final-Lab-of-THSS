#ifndef SYSY_IR_VALUE_H
#define SYSY_IR_VALUE_H

#include "ir/Type.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace sysy {

class User;
class Value;

class Use {
public:
  Use(User *user, Value *value, std::size_t operandIndex);
  ~Use();

  Use(const Use &) = delete;
  Use &operator=(const Use &) = delete;

  User *getUser() const { return user_; }
  Value *getValue() const { return value_; }
  std::size_t getOperandIndex() const { return operandIndex_; }

  void set(Value *newValue);

private:
  User *user_;
  Value *value_;
  std::size_t operandIndex_;
};

class Value {
public:
  Value(Type *type, std::string name = "")
      : type_(type), name_(std::move(name)) {}
  virtual ~Value() = default;

  Value(const Value &) = delete;
  Value &operator=(const Value &) = delete;

  Type *getType() const { return type_; }
  const std::string &getName() const { return name_; }
  void setName(std::string name) { name_ = std::move(name); }

  const std::vector<Use *> &getUses() const { return uses_; }
  void addUse(Use *use);
  void removeUse(Use *use);
  void replaceAllUsesWith(Value *newValue);

  virtual std::string getRef() const { return "%" + name_; }

private:
  Type *type_;
  std::string name_;
  std::vector<Use *> uses_;
};

class User : public Value {
public:
  User(Type *type, std::string name = "") : Value(type, std::move(name)) {}
  ~User() override = default;

  void addOperand(Value *val);
  Value *getOperand(std::size_t idx) const;
  void setOperand(std::size_t idx, Value *val);
  std::size_t getNumOperands() const { return operands_.size(); }

protected:
  std::vector<std::unique_ptr<Use>> operands_;
};

} // namespace sysy

#endif // SYSY_IR_VALUE_H
