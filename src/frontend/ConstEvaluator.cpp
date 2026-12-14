#include "frontend/ConstEvaluator.h"

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace sysy {

int32_t parseIntLiteral(const std::string &text) {
  unsigned long long value = std::stoull(text, nullptr, 0);
  return static_cast<int32_t>(static_cast<uint32_t>(value));
}

int32_t ConstEvaluator::evalConstExp(SysYParser::ConstExpContext *ctx) const {
  return evalAdd(ctx->addExp());
}

int32_t ConstEvaluator::evalExp(SysYParser::ExpContext *ctx) const {
  return evalAdd(ctx->addExp());
}

int32_t ConstEvaluator::evalCond(SysYParser::CondContext *ctx) const {
  return evalLOr(ctx->lOrExp());
}

int32_t ConstEvaluator::evalLOr(SysYParser::LOrExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleLOrExpContext *>(ctx)) {
    return evalLAnd(single->lAndExp());
  }
  auto *bin = static_cast<SysYParser::BinaryLOrExpContext *>(ctx);
  if (evalLOr(bin->lOrExp()) != 0) {
    return 1;
  }
  return evalLAnd(bin->lAndExp()) != 0 ? 1 : 0;
}

int32_t ConstEvaluator::evalLAnd(SysYParser::LAndExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleLAndExpContext *>(ctx)) {
    return evalEq(single->eqExp());
  }
  auto *bin = static_cast<SysYParser::BinaryLAndExpContext *>(ctx);
  if (evalLAnd(bin->lAndExp()) == 0) {
    return 0;
  }
  return evalEq(bin->eqExp()) != 0 ? 1 : 0;
}

int32_t ConstEvaluator::evalEq(SysYParser::EqExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleEqExpContext *>(ctx)) {
    return evalRel(single->relExp());
  }
  auto *bin = static_cast<SysYParser::BinaryEqExpContext *>(ctx);
  int32_t lhs = evalEq(bin->eqExp());
  int32_t rhs = evalRel(bin->relExp());
  if (bin->EQ()) {
    return lhs == rhs ? 1 : 0;
  }
  return lhs != rhs ? 1 : 0;
}

int32_t ConstEvaluator::evalRel(SysYParser::RelExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleRelExpContext *>(ctx)) {
    return evalAdd(single->addExp());
  }
  auto *bin = static_cast<SysYParser::BinaryRelExpContext *>(ctx);
  int32_t lhs = evalRel(bin->relExp());
  int32_t rhs = evalAdd(bin->addExp());
  if (bin->LT()) {
    return lhs < rhs ? 1 : 0;
  }
  if (bin->GT()) {
    return lhs > rhs ? 1 : 0;
  }
  if (bin->LE()) {
    return lhs <= rhs ? 1 : 0;
  }
  return lhs >= rhs ? 1 : 0;
}

int32_t ConstEvaluator::evalAdd(SysYParser::AddExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleAddExpContext *>(ctx)) {
    return evalMul(single->mulExp());
  }
  auto *bin = static_cast<SysYParser::BinaryAddExpContext *>(ctx);
  uint32_t lhs = static_cast<uint32_t>(evalAdd(bin->addExp()));
  uint32_t rhs = static_cast<uint32_t>(evalMul(bin->mulExp()));
  if (bin->PLUS()) {
    return static_cast<int32_t>(lhs + rhs);
  }
  return static_cast<int32_t>(lhs - rhs);
}

int32_t ConstEvaluator::evalMul(SysYParser::MulExpContext *ctx) const {
  if (auto *single = dynamic_cast<SysYParser::SingleMulExpContext *>(ctx)) {
    return evalUnary(single->unaryExp());
  }
  auto *bin = static_cast<SysYParser::BinaryMulExpContext *>(ctx);
  int32_t lhs = evalMul(bin->mulExp());
  int32_t rhs = evalUnary(bin->unaryExp());
  if (bin->MUL()) {
    return static_cast<int32_t>(static_cast<uint32_t>(lhs) *
                                static_cast<uint32_t>(rhs));
  }
  if (rhs == 0) {
    throw std::runtime_error("Division by zero in constant expression");
  }
  if (lhs == std::numeric_limits<int32_t>::min() && rhs == -1) {
    return bin->DIV() ? std::numeric_limits<int32_t>::min() : 0;
  }
  return bin->DIV() ? (lhs / rhs) : (lhs % rhs);
}

int32_t ConstEvaluator::evalUnary(SysYParser::UnaryExpContext *ctx) const {
  if (auto *primary = dynamic_cast<SysYParser::PrimaryUnaryExpContext *>(ctx)) {
    return evalPrimary(primary->primaryExp());
  }
  if (auto *unary = dynamic_cast<SysYParser::UnaryOpExpContext *>(ctx)) {
    int32_t val = evalUnary(unary->unaryExp());
    auto *op = unary->unaryOp();
    if (op->PLUS()) {
      return val;
    }
    if (op->MINUS()) {
      return static_cast<int32_t>(-static_cast<uint32_t>(val));
    }
    return val == 0 ? 1 : 0;
  }
  throw std::runtime_error("Function call not allowed in constant expression");
}

int32_t ConstEvaluator::evalPrimary(SysYParser::PrimaryExpContext *ctx) const {
  if (auto *paren = dynamic_cast<SysYParser::ParenExpContext *>(ctx)) {
    return evalCond(paren->cond());
  }
  if (auto *lval = dynamic_cast<SysYParser::LValExpContext *>(ctx)) {
    return evalLVal(lval->lVal());
  }
  auto *num = static_cast<SysYParser::NumberExpContext *>(ctx);
  return parseIntLiteral(num->number()->INTEGER_CONST()->getText());
}

int32_t ConstEvaluator::evalLVal(SysYParser::LValContext *ctx) const {
  std::string name = ctx->IDENT()->getText();
  const Symbol *sym = symbols_.lookupVariable(name);
  if (!sym || !sym->isConst) {
    throw std::runtime_error(
        "Non-constant identifier in constant expression: " + name);
  }
  const auto &indexExps = ctx->exp();
  if (!sym->isArray()) {
    return sym->constValues.empty() ? 0 : sym->constValues[0];
  }
  std::size_t flatIndex = 0;
  for (std::size_t i = 0; i < sym->dims.size(); ++i) {
    int32_t idx = (i < indexExps.size()) ? evalExp(indexExps[i]) : 0;
    flatIndex = flatIndex * sym->dims[i] + static_cast<std::size_t>(idx);
  }
  if (flatIndex < sym->constValues.size()) {
    return sym->constValues[flatIndex];
  }
  return 0;
}

} // namespace sysy
