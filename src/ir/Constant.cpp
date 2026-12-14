#include "ir/Constant.h"

#include <cstdio>

namespace sysy {

std::string ConstantZero::getRef() const {
  if (getType()->isInteger()) {
    return "0";
  }
  return "zeroinitializer";
}

ConstantArray::ConstantArray(ArrayType *type, std::vector<Constant *> elements)
    : Constant(type), elements_(std::move(elements)), allZero_(true) {
  for (const Constant *elem : elements_) {
    if (!elem->isZeroValue()) {
      allZero_ = false;
      break;
    }
  }
}

std::string ConstantArray::getRef() const {
  if (allZero_) {
    return "zeroinitializer";
  }
  std::string result = "[";
  for (std::size_t i = 0; i < elements_.size(); ++i) {
    if (i > 0) {
      result += ", ";
    }
    result +=
        elements_[i]->getType()->toString() + " " + elements_[i]->getRef();
  }
  result += "]";
  return result;
}

std::string ConstantString::getRef() const {
  std::string result = "c\"";
  for (unsigned char ch : bytes_) {
    if (ch >= 0x20 && ch <= 0x7E && ch != '"' && ch != '\\') {
      result.push_back(static_cast<char>(ch));
    } else {
      char buf[4];
      std::snprintf(buf, sizeof(buf), "\\%02X", static_cast<unsigned>(ch));
      result += buf;
    }
  }
  result += "\"";
  return result;
}

void GlobalVariable::print(std::ostream &os) const {
  os << getRef() << " = ";
  if (isPrivate_) {
    os << "private unnamed_addr constant ";
  } else {
    os << "dso_local " << (isConst_ ? "constant " : "global ");
  }
  Type *valType = getValueType();
  os << valType->toString() << " ";
  if (initializer_) {
    os << initializer_->getRef();
  } else {
    os << "zeroinitializer";
  }
  if (dynamic_cast<const ConstantString *>(initializer_) != nullptr) {
    os << ", align 1";
  } else {
    os << ", align 4";
  }
  os << "\n";
}

} // namespace sysy
