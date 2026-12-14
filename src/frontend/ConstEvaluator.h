#ifndef SYSY_FRONTEND_CONSTEVALUATOR_H
#define SYSY_FRONTEND_CONSTEVALUATOR_H

#include "SysYParser.h"
#include "frontend/SymbolTable.h"

#include <cstdint>
#include <string>

namespace sysy {

int32_t parseIntLiteral(const std::string &text);

class ConstEvaluator {
public:
  explicit ConstEvaluator(const SymbolTable &symbols) : symbols_(symbols) {}

  int32_t evalConstExp(SysYParser::ConstExpContext *ctx) const;
  int32_t evalExp(SysYParser::ExpContext *ctx) const;
  int32_t evalCond(SysYParser::CondContext *ctx) const;

private:
  int32_t evalLOr(SysYParser::LOrExpContext *ctx) const;
  int32_t evalLAnd(SysYParser::LAndExpContext *ctx) const;
  int32_t evalEq(SysYParser::EqExpContext *ctx) const;
  int32_t evalRel(SysYParser::RelExpContext *ctx) const;
  int32_t evalAdd(SysYParser::AddExpContext *ctx) const;
  int32_t evalMul(SysYParser::MulExpContext *ctx) const;
  int32_t evalUnary(SysYParser::UnaryExpContext *ctx) const;
  int32_t evalPrimary(SysYParser::PrimaryExpContext *ctx) const;
  int32_t evalLVal(SysYParser::LValContext *ctx) const;

  const SymbolTable &symbols_;
};

} // namespace sysy

#endif // SYSY_FRONTEND_CONSTEVALUATOR_H
