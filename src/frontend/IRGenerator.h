#ifndef SYSY_FRONTEND_IRGENERATOR_H
#define SYSY_FRONTEND_IRGENERATOR_H

#include "SysYParserBaseVisitor.h"
#include "frontend/ConstEvaluator.h"
#include "frontend/SymbolTable.h"
#include "ir/IRBuilder.h"
#include "ir/Module.h"

#include <any>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sysy {

class IRGenerator : public SysYParserBaseVisitor {
public:
  explicit IRGenerator(std::string moduleName = "sysy_module");

  std::unique_ptr<Module> generate(SysYParser::ProgramContext *program);

  std::any visitProgram(SysYParser::ProgramContext *ctx) override;
  std::any visitCompUnit(SysYParser::CompUnitContext *ctx) override;
  std::any visitConstDecl(SysYParser::ConstDeclContext *ctx) override;
  std::any visitVarDecl(SysYParser::VarDeclContext *ctx) override;
  std::any visitFuncDef(SysYParser::FuncDefContext *ctx) override;
  std::any visitBlock(SysYParser::BlockContext *ctx) override;
  std::any visitAssignStmt(SysYParser::AssignStmtContext *ctx) override;
  std::any visitExpStmt(SysYParser::ExpStmtContext *ctx) override;
  std::any visitBlockStmt(SysYParser::BlockStmtContext *ctx) override;
  std::any visitIfStmt(SysYParser::IfStmtContext *ctx) override;
  std::any visitWhileStmt(SysYParser::WhileStmtContext *ctx) override;
  std::any visitBreakStmt(SysYParser::BreakStmtContext *ctx) override;
  std::any visitContinueStmt(SysYParser::ContinueStmtContext *ctx) override;
  std::any visitReturnStmt(SysYParser::ReturnStmtContext *ctx) override;

private:
  struct LoopContext {
    BasicBlock *continueTarget;
    BasicBlock *breakTarget;
  };

  void registerRuntimeFunctions();

  std::string mangleGlobalName(const std::string &name);
  std::string mangleFunctionName(const std::string &name);
  std::string nextConstArrayName();
  std::string nextStringName();

  Type *buildArrayType(const std::vector<std::size_t> &dims,
                       std::size_t startDim = 0);
  Constant *buildConstantArray(const std::vector<std::size_t> &dims,
                               std::size_t level, std::size_t offset,
                               const std::vector<std::size_t> &strides,
                               const std::vector<int32_t> &values);

  static std::vector<std::size_t>
  computeStrides(const std::vector<std::size_t> &dims);

  void flattenConstInitList(SysYParser::ListConstInitValContext *ctx,
                            const std::vector<std::size_t> &dims,
                            const std::vector<std::size_t> &strides,
                            std::size_t level, std::size_t &pos,
                            std::vector<int32_t> &out);

  void flattenGlobalInitList(SysYParser::ListInitValContext *ctx,
                             const std::vector<std::size_t> &dims,
                             const std::vector<std::size_t> &strides,
                             std::size_t level, std::size_t &pos,
                             std::vector<int32_t> &out);

  void flattenLocalInitList(SysYParser::ListInitValContext *ctx,
                            const std::vector<std::size_t> &dims,
                            const std::vector<std::size_t> &strides,
                            std::size_t level, std::size_t &pos,
                            std::vector<SysYParser::ExpContext *> &out);

  void emitConstDef(SysYParser::ConstDefContext *ctx);
  void emitVarDef(SysYParser::VarDefContext *ctx);
  void emitLocalArrayInit(Value *arrayPtr, const std::vector<std::size_t> &dims,
                          const std::vector<SysYParser::ExpContext *> &exps);
  void emitZeroFillLoop(Value *baseI32Ptr, std::size_t count);
  void emitBlockItems(SysYParser::BlockContext *ctx);

  // Condition & short-circuit codegen.
  void emitCondBranch(SysYParser::CondContext *ctx, BasicBlock *trueBB,
                      BasicBlock *falseBB);
  void emitLOrBranch(SysYParser::LOrExpContext *ctx, BasicBlock *trueBB,
                     BasicBlock *falseBB);
  void emitLAndBranch(SysYParser::LAndExpContext *ctx, BasicBlock *trueBB,
                      BasicBlock *falseBB);
  Value *emitCondAsInt32(SysYParser::CondContext *ctx);

  // Expression codegen.
  Value *emitExp(SysYParser::ExpContext *ctx);
  Value *emitEqExp(SysYParser::EqExpContext *ctx);
  Value *emitRelExp(SysYParser::RelExpContext *ctx);
  Value *emitAddExp(SysYParser::AddExpContext *ctx);
  Value *emitMulExp(SysYParser::MulExpContext *ctx);
  Value *emitUnaryExp(SysYParser::UnaryExpContext *ctx);
  Value *emitPrimaryExp(SysYParser::PrimaryExpContext *ctx);
  Value *emitCallExp(SysYParser::CallExpContext *ctx);
  Value *emitLValAddress(SysYParser::LValContext *ctx);
  Value *emitLValValue(SysYParser::LValContext *ctx);
  Value *emitStringLiteral(const std::string &rawLiteral);

  Value *ensureInt1(Value *val);
  Value *ensureInt32(Value *val);

  std::unique_ptr<Module> module_;
  IRBuilder builder_;
  SymbolTable symbols_;
  ConstEvaluator constEval_;
  std::vector<LoopContext> loopStack_;

  std::size_t globalCounter_ = 0;
  std::size_t funcCounter_ = 0;
  std::size_t constArrCounter_ = 0;
  std::size_t stringCounter_ = 0;
};

} // namespace sysy

#endif // SYSY_FRONTEND_IRGENERATOR_H
