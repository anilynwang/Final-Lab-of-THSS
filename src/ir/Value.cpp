#include "ir/Value.h"

#include <algorithm>
#include <cassert>

namespace sysy {

Use::Use(User *user, Value *value, std::size_t operandIndex)
    : user_(user), value_(value), operandIndex_(operandIndex) {
  if (value_) {
    value_->addUse(this);
  }
}

Use::~Use() {
  if (value_) {
    value_->removeUse(this);
  }
}

void Use::set(Value *newValue) {
  if (value_ == newValue) {
    return;
  }
  if (value_) {
    value_->removeUse(this);
  }
  value_ = newValue;
  if (value_) {
    value_->addUse(this);
  }
}

void Value::addUse(Use *use) {
  uses_.push_back(use);
}

void Value::removeUse(Use *use) {
  auto it = std::find(uses_.begin(), uses_.end(), use);
  if (it != uses_.end()) {
    uses_.erase(it);
  }
}

void Value::replaceAllUsesWith(Value *newValue) {
  // Copy uses because Use::set mutates uses_.
  std::vector<Use *> snapshot = uses_;
  for (Use *use : snapshot) {
    use->set(newValue);
  }
}

void User::addOperand(Value *val) {
  operands_.push_back(std::make_unique<Use>(this, val, operands_.size()));
}

Value *User::getOperand(std::size_t idx) const {
  assert(idx < operands_.size());
  return operands_[idx]->getValue();
}

void User::setOperand(std::size_t idx, Value *val) {
  assert(idx < operands_.size());
  operands_[idx]->set(val);
}

} // namespace sysy
