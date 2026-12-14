#include "ir/Type.h"

namespace sysy {

std::string FunctionType::toString() const {
  std::string result = returnType_->toString() + " (";
  for (std::size_t i = 0; i < paramTypes_.size(); ++i) {
    if (i > 0) {
      result += ", ";
    }
    result += paramTypes_[i]->toString();
  }
  if (isVarArg_) {
    if (!paramTypes_.empty()) {
      result += ", ";
    }
    result += "...";
  }
  result += ")";
  return result;
}

} // namespace sysy
