#include "frontend/IRGenerator.h"

#include <algorithm>
#include <cassert>
#include <stdexcept>

namespace sysy {

namespace {

std::string shortPrefix(const std::string &name) {
  constexpr std::size_t kMaxLen = 32;
  if (name.size() <= kMaxLen) {
    return name;
  }
  return name.substr(0, kMaxLen);
}

std::string unescapeStringLiteral(const std::string &raw) {
  std::string result;
  if (raw.size() < 2) {
    result.push_back('\0');
    return result;
  }
  for (std::size_t i = 1; i + 1 < raw.size(); ++i) {
    if (raw[i] == '\\' && i + 2 < raw.size()) {
      char next = raw[++i];
      switch (next) {
      case 'n':
        result.push_back('\n');
        break;
      case 't':
        result.push_back('\t');
        break;
      case 'r':
        result.push_back('\r');
        break;
      case '\\':
        result.push_back('\\');
        break;
      case '"':
        result.push_back('"');
        break;
      case '\'':
        result.push_back('\'');
        break;
      case '0':
        result.push_back('\0');
        break;
      default:
        result.push_back(next);
        break;
      }
    } else {
      result.push_back(raw[i]);
    }
  }
  result.push_back('\0');
  return result;
}

} // namespace

IRGenerator::IRGenerator(std::string moduleName)
    : module_(std::make_unique<Module>(std::move(moduleName))),
      builder_(module_.get()),
      constEval_(symbols_) {
  registerRuntimeFunctions();
}

void IRGenerator::registerRuntimeFunctions() {
  Type *voidTy = module_->getVoidType();
  Type *i32Ty = module_->getInt32Type();
  Type *i32PtrTy = module_->getPointerType(i32Ty);
  Type *i8PtrTy = module_->getPointerType(module_->getInt8Type());

  auto addDecl = [&](const std::string &name, Type *retTy,
                     std::vector<Type *> params, bool isVarArg = false) {
    FunctionType *fnTy =
        module_->getFunctionType(retTy, std::move(params), isVarArg);
    Function *fn = module_->createFunction(fnTy, name, /*isDeclaration=*/true);
    symbols_.declareFunction(name, fn);
  };

  addDecl("getint", i32Ty, {});
  addDecl("getch", i32Ty, {});
  addDecl("getarray", i32Ty, {i32PtrTy});
  addDecl("putint", voidTy, {i32Ty});
  addDecl("putch", voidTy, {i32Ty});
  addDecl("putarray", voidTy, {i32Ty, i32PtrTy});
  addDecl("putf", voidTy, {i8PtrTy}, /*isVarArg=*/true);
  addDecl("_sysy_starttime", voidTy, {i32Ty});
  addDecl("_sysy_stoptime", voidTy, {i32Ty});
}

std::string IRGenerator::mangleGlobalName(const std::string &name) {
  return "sysy_g_" + std::to_string(globalCounter_++) + "_" + shortPrefix(name);
}

std::string IRGenerator::mangleFunctionName(const std::string &name) {
  if (name == "main") {
    return "main";
  }
  return "sysy_f_" + std::to_string(funcCounter_++) + "_" + shortPrefix(name);
}

std::string IRGenerator::nextConstArrayName() {
  return "sysy_c_" + std::to_string(constArrCounter_++);
}

std::string IRGenerator::nextStringName() {
  return ".str." + std::to_string(stringCounter_++);
}

std::unique_ptr<Module>
IRGenerator::generate(SysYParser::ProgramContext *program) {
  visitProgram(program);
  return std::move(module_);
}

std::any IRGenerator::visitProgram(SysYParser::ProgramContext *ctx) {
  return visitCompUnit(ctx->compUnit());
}

std::any IRGenerator::visitCompUnit(SysYParser::CompUnitContext *ctx) {
  for (auto *child : ctx->children) {
    visit(child);
  }
  return nullptr;
}

Type *IRGenerator::buildArrayType(const std::vector<std::size_t> &dims,
                                  std::size_t startDim) {
  Type *cur = module_->getInt32Type();
  for (std::size_t i = dims.size(); i > startDim; --i) {
    cur = module_->getArrayType(cur, dims[i - 1]);
  }
  return cur;
}

std::vector<std::size_t>
IRGenerator::computeStrides(const std::vector<std::size_t> &dims) {
  std::vector<std::size_t> strides(dims.size(), 1);
  if (dims.empty()) {
    return strides;
  }
  strides.back() = dims.back();
  for (std::size_t i = dims.size() - 1; i > 0; --i) {
    strides[i - 1] = dims[i - 1] * strides[i];
  }
  return strides;
}

Constant *
IRGenerator::buildConstantArray(const std::vector<std::size_t> &dims,
                                std::size_t level, std::size_t offset,
                                const std::vector<std::size_t> &strides,
                                const std::vector<int32_t> &values) {
  Type *subType = buildArrayType(dims, level);
  std::size_t count = strides[level];
  bool allZero = true;
  for (std::size_t i = 0; i < count; ++i) {
    if (values[offset + i] != 0) {
      allZero = false;
      break;
    }
  }
  if (allZero) {
    return module_->getConstantZero(subType);
  }

  auto *arrType = static_cast<ArrayType *>(subType);
  std::vector<Constant *> elements;
  elements.reserve(dims[level]);
  if (level + 1 == dims.size()) {
    for (std::size_t i = 0; i < dims[level]; ++i) {
      elements.push_back(module_->getInt32(values[offset + i]));
    }
  } else {
    std::size_t childStride = strides[level + 1];
    for (std::size_t i = 0; i < dims[level]; ++i) {
      elements.push_back(buildConstantArray(
          dims, level + 1, offset + i * childStride, strides, values));
    }
  }
  return module_->getConstantArray(arrType, std::move(elements));
}

void IRGenerator::flattenConstInitList(SysYParser::ListConstInitValContext *ctx,
                                       const std::vector<std::size_t> &dims,
                                       const std::vector<std::size_t> &strides,
                                       std::size_t level, std::size_t &pos,
                                       std::vector<int32_t> &out) {
  std::size_t startPos = pos;
  std::size_t blockSize = (level < dims.size()) ? strides[level] : 1;
  std::size_t endPos = std::min(startPos + blockSize, out.size());

  for (auto *item : ctx->constInitVal()) {
    if (pos >= endPos) {
      break;
    }
    if (auto *scalar =
            dynamic_cast<SysYParser::ScalarConstInitValContext *>(item)) {
      out[pos++] = constEval_.evalConstExp(scalar->constExp());
    } else {
      auto *nested = static_cast<SysYParser::ListConstInitValContext *>(item);
      std::size_t nextLevel = dims.size();
      for (std::size_t cand = level + 1; cand < dims.size(); ++cand) {
        if ((pos - startPos) % strides[cand] == 0) {
          nextLevel = cand;
          break;
        }
      }
      flattenConstInitList(nested, dims, strides, nextLevel, pos, out);
    }
  }
  pos = endPos;
}

void IRGenerator::flattenGlobalInitList(SysYParser::ListInitValContext *ctx,
                                        const std::vector<std::size_t> &dims,
                                        const std::vector<std::size_t> &strides,
                                        std::size_t level, std::size_t &pos,
                                        std::vector<int32_t> &out) {
  std::size_t startPos = pos;
  std::size_t blockSize = (level < dims.size()) ? strides[level] : 1;
  std::size_t endPos = std::min(startPos + blockSize, out.size());

  for (auto *item : ctx->initVal()) {
    if (pos >= endPos) {
      break;
    }
    if (auto *scalar = dynamic_cast<SysYParser::ScalarInitValContext *>(item)) {
      out[pos++] = constEval_.evalExp(scalar->exp());
    } else {
      auto *nested = static_cast<SysYParser::ListInitValContext *>(item);
      std::size_t nextLevel = dims.size();
      for (std::size_t cand = level + 1; cand < dims.size(); ++cand) {
        if ((pos - startPos) % strides[cand] == 0) {
          nextLevel = cand;
          break;
        }
      }
      flattenGlobalInitList(nested, dims, strides, nextLevel, pos, out);
    }
  }
  pos = endPos;
}

void IRGenerator::flattenLocalInitList(
    SysYParser::ListInitValContext *ctx, const std::vector<std::size_t> &dims,
    const std::vector<std::size_t> &strides, std::size_t level,
    std::size_t &pos, std::vector<SysYParser::ExpContext *> &out) {
  std::size_t startPos = pos;
  std::size_t blockSize = (level < dims.size()) ? strides[level] : 1;
  std::size_t endPos = std::min(startPos + blockSize, out.size());

  for (auto *item : ctx->initVal()) {
    if (pos >= endPos) {
      break;
    }
    if (auto *scalar = dynamic_cast<SysYParser::ScalarInitValContext *>(item)) {
      out[pos++] = scalar->exp();
    } else {
      auto *nested = static_cast<SysYParser::ListInitValContext *>(item);
      std::size_t nextLevel = dims.size();
      for (std::size_t cand = level + 1; cand < dims.size(); ++cand) {
        if ((pos - startPos) % strides[cand] == 0) {
          nextLevel = cand;
          break;
        }
      }
      flattenLocalInitList(nested, dims, strides, nextLevel, pos, out);
    }
  }
  pos = endPos;
}

std::any IRGenerator::visitConstDecl(SysYParser::ConstDeclContext *ctx) {
  for (auto *def : ctx->constDef()) {
    emitConstDef(def);
  }
  return nullptr;
}

void IRGenerator::emitConstDef(SysYParser::ConstDefContext *ctx) {
  std::string name = ctx->IDENT()->getText();
  std::vector<std::size_t> dims;
  for (auto *dimExp : ctx->constExp()) {
    int32_t dimVal = constEval_.evalConstExp(dimExp);
    dims.push_back(static_cast<std::size_t>(dimVal));
  }

  Symbol sym;
  sym.name = name;
  sym.dims = dims;
  sym.isConst = true;

  if (dims.empty()) {
    auto *scalarInit = static_cast<SysYParser::ScalarConstInitValContext *>(
        ctx->constInitVal());
    int32_t val = constEval_.evalConstExp(scalarInit->constExp());
    sym.constValues = {val};
    if (symbols_.isGlobalScope()) {
      sym.address = module_->createGlobalVariable(
          module_->getInt32Type(), mangleGlobalName(name),
          module_->getInt32(val), /*isConst=*/true);
    }
    symbols_.declareVariable(std::move(sym));
    return;
  }

  std::vector<std::size_t> strides = computeStrides(dims);
  std::size_t total = strides[0];
  std::vector<int32_t> values(total, 0);
  if (auto *listInit = dynamic_cast<SysYParser::ListConstInitValContext *>(
          ctx->constInitVal())) {
    std::size_t pos = 0;
    flattenConstInitList(listInit, dims, strides, 0, pos, values);
  }
  sym.constValues = values;

  Type *arrType = buildArrayType(dims);
  Constant *initConst = buildConstantArray(dims, 0, 0, strides, values);
  if (symbols_.isGlobalScope()) {
    sym.address = module_->createGlobalVariable(arrType, mangleGlobalName(name),
                                                initConst, /*isConst=*/true);
  } else {
    // Local constant arrays are immutable compile-time constants; hoist them
    // to private constant globals to avoid stack overhead on every entry.
    sym.address = module_->createGlobalVariable(arrType, nextConstArrayName(),
                                                initConst, /*isConst=*/true,
                                                /*isPrivate=*/true);
  }
  symbols_.declareVariable(std::move(sym));
}

std::any IRGenerator::visitVarDecl(SysYParser::VarDeclContext *ctx) {
  for (auto *def : ctx->varDef()) {
    emitVarDef(def);
  }
  return nullptr;
}

void IRGenerator::emitVarDef(SysYParser::VarDefContext *ctx) {
  std::string name;
  std::vector<SysYParser::ConstExpContext *> dimExps;
  SysYParser::InitValContext *initVal = nullptr;

  if (auto *uninit = dynamic_cast<SysYParser::UninitVarDefContext *>(ctx)) {
    name = uninit->IDENT()->getText();
    dimExps = uninit->constExp();
  } else {
    auto *initDef = static_cast<SysYParser::InitVarDefContext *>(ctx);
    name = initDef->IDENT()->getText();
    dimExps = initDef->constExp();
    initVal = initDef->initVal();
  }

  std::vector<std::size_t> dims;
  for (auto *dimExp : dimExps) {
    int32_t dimVal = constEval_.evalConstExp(dimExp);
    dims.push_back(static_cast<std::size_t>(dimVal));
  }

  Symbol sym;
  sym.name = name;
  sym.dims = dims;
  sym.isConst = false;

  if (symbols_.isGlobalScope()) {
    if (dims.empty()) {
      int32_t val = 0;
      if (initVal) {
        auto *scalar = static_cast<SysYParser::ScalarInitValContext *>(initVal);
        val = constEval_.evalExp(scalar->exp());
      }
      sym.address = module_->createGlobalVariable(
          module_->getInt32Type(), mangleGlobalName(name),
          module_->getInt32(val), /*isConst=*/false);
    } else {
      Type *arrType = buildArrayType(dims);
      Constant *initConst = module_->getConstantZero(arrType);
      if (initVal) {
        std::vector<std::size_t> strides = computeStrides(dims);
        std::vector<int32_t> values(strides[0], 0);
        auto *listInit = static_cast<SysYParser::ListInitValContext *>(initVal);
        std::size_t pos = 0;
        flattenGlobalInitList(listInit, dims, strides, 0, pos, values);
        initConst = buildConstantArray(dims, 0, 0, strides, values);
      }
      sym.address = module_->createGlobalVariable(
          arrType, mangleGlobalName(name), initConst, /*isConst=*/false);
    }
    symbols_.declareVariable(std::move(sym));
    return;
  }

  // Local variable definition.
  if (builder_.getInsertBlock()->hasTerminator()) {
    return;
  }

  if (dims.empty()) {
    Value *initValue = nullptr;
    if (initVal) {
      auto *scalar = static_cast<SysYParser::ScalarInitValContext *>(initVal);
      initValue = emitExp(scalar->exp());
    }
    AllocaInst *allocaInst =
        builder_.createEntryAlloca(module_->getInt32Type());
    if (initValue) {
      builder_.createStore(initValue, allocaInst);
    }
    sym.address = allocaInst;
    symbols_.declareVariable(std::move(sym));
    return;
  }

  Type *arrType = buildArrayType(dims);
  AllocaInst *allocaInst = builder_.createEntryAlloca(arrType);
  if (initVal) {
    std::vector<std::size_t> strides = computeStrides(dims);
    std::vector<SysYParser::ExpContext *> exps(strides[0], nullptr);
    auto *listInit = static_cast<SysYParser::ListInitValContext *>(initVal);
    std::size_t pos = 0;
    flattenLocalInitList(listInit, dims, strides, 0, pos, exps);
    emitLocalArrayInit(allocaInst, dims, exps);
  }
  sym.address = allocaInst;
  symbols_.declareVariable(std::move(sym));
}

void IRGenerator::emitZeroFillLoop(Value *baseI32Ptr, std::size_t count) {
  Function *fn = builder_.getCurrentFunction();
  AllocaInst *idxSlot =
      builder_.createEntryAlloca(module_->getInt32Type(), "zi");
  builder_.createStore(builder_.getInt32(0), idxSlot);

  BasicBlock *condBB = fn->createBasicBlock("zero.cond");
  BasicBlock *bodyBB = fn->createBasicBlock("zero.body");
  BasicBlock *endBB = fn->createBasicBlock("zero.end");

  builder_.createBr(condBB);

  builder_.setInsertPoint(condBB);
  Value *curIdx = builder_.createLoad(idxSlot);
  Value *cond =
      builder_.createICmp(ICmpInst::Predicate::SLT, curIdx,
                          builder_.getInt32(static_cast<int32_t>(count)));
  builder_.createCondBr(cond, bodyBB, endBB);

  builder_.setInsertPoint(bodyBB);
  Value *elemPtr = builder_.createGEP(baseI32Ptr, {curIdx}, /*inBounds=*/false);
  builder_.createStore(builder_.getInt32(0), elemPtr);
  Value *nextIdx = builder_.createAdd(curIdx, builder_.getInt32(1));
  builder_.createStore(nextIdx, idxSlot);
  builder_.createBr(condBB);

  builder_.setInsertPoint(endBB);
}

void IRGenerator::emitLocalArrayInit(
    Value *arrayPtr, const std::vector<std::size_t> &dims,
    const std::vector<SysYParser::ExpContext *> &exps) {
  std::size_t total = exps.size();
  if (total == 0) {
    return;
  }

  // Obtain flat i32* pointing to element [0]...[0].
  std::vector<Value *> zeroIndices(dims.size() + 1, builder_.getInt32(0));
  Value *baseI32Ptr =
      builder_.createGEP(arrayPtr, zeroIndices, /*inBounds=*/true);

  constexpr std::size_t kInlineStoreThreshold = 16;
  if (total <= kInlineStoreThreshold) {
    for (std::size_t i = 0; i < total; ++i) {
      Value *val = exps[i] ? emitExp(exps[i]) : builder_.getInt32(0);
      Value *elemPtr =
          (i == 0)
              ? baseI32Ptr
              : builder_.createGEP(baseI32Ptr,
                                   {builder_.getInt32(static_cast<int32_t>(i))},
                                   /*inBounds=*/false);
      builder_.createStore(val, elemPtr);
    }
    return;
  }

  bool hasImplicitZero = false;
  for (auto *exp : exps) {
    if (exp == nullptr) {
      hasImplicitZero = true;
      break;
    }
  }
  if (hasImplicitZero) {
    emitZeroFillLoop(baseI32Ptr, total);
  }
  for (std::size_t i = 0; i < total; ++i) {
    if (!exps[i]) {
      continue;
    }
    Value *val = emitExp(exps[i]);
    Value *elemPtr =
        (i == 0)
            ? baseI32Ptr
            : builder_.createGEP(baseI32Ptr,
                                 {builder_.getInt32(static_cast<int32_t>(i))},
                                 /*inBounds=*/false);
    builder_.createStore(val, elemPtr);
  }
}

std::any IRGenerator::visitFuncDef(SysYParser::FuncDefContext *ctx) {
  std::string sourceName = ctx->IDENT()->getText();
  bool isVoid = (ctx->funcType()->VOID() != nullptr);
  Type *retType = isVoid ? static_cast<Type *>(module_->getVoidType())
                         : static_cast<Type *>(module_->getInt32Type());

  struct ParamInfo {
    std::string name;
    Type *irType;
    std::vector<std::size_t> dims;
    bool isArray;
  };
  std::vector<ParamInfo> paramInfos;
  std::vector<Type *> paramTypes;

  if (ctx->funcFParams()) {
    for (auto *param : ctx->funcFParams()->funcFParam()) {
      ParamInfo info;
      info.name = param->IDENT()->getText();
      info.isArray = !param->L_BRACKT().empty();
      if (!info.isArray) {
        info.irType = module_->getInt32Type();
      } else {
        info.dims.push_back(0); // Omitted first dimension.
        for (auto *dimExp : param->exp()) {
          int32_t dimVal = constEval_.evalExp(dimExp);
          info.dims.push_back(static_cast<std::size_t>(dimVal));
        }
        Type *elemType = buildArrayType(info.dims, /*startDim=*/1);
        info.irType = module_->getPointerType(elemType);
      }
      paramTypes.push_back(info.irType);
      paramInfos.push_back(std::move(info));
    }
  }

  FunctionType *fnType =
      module_->getFunctionType(retType, std::move(paramTypes));
  Function *fn = module_->createFunction(fnType, mangleFunctionName(sourceName),
                                         /*isDeclaration=*/false);
  symbols_.declareFunction(sourceName, fn);

  BasicBlock *entryBB = fn->createBasicBlock("entry");
  builder_.setInsertPoint(entryBB);

  symbols_.enterScope();
  for (std::size_t i = 0; i < paramInfos.size(); ++i) {
    const ParamInfo &info = paramInfos[i];
    Argument *arg = fn->getArgument(i);
    Symbol sym;
    sym.name = info.name;
    sym.dims = info.dims;
    sym.isConst = false;
    sym.isArrayParam = info.isArray;

    if (info.isArray) {
      sym.address = arg;
    } else {
      AllocaInst *slot =
          builder_.createEntryAlloca(module_->getInt32Type(), "p");
      builder_.createStore(arg, slot);
      sym.address = slot;
    }
    symbols_.declareVariable(std::move(sym));
  }

  emitBlockItems(ctx->block());

  if (!builder_.getInsertBlock()->hasTerminator()) {
    if (isVoid) {
      builder_.createRet(nullptr);
    } else {
      builder_.createRet(builder_.getInt32(0));
    }
  }

  symbols_.exitScope();
  fn->removeUnreachableBlocks();
  return nullptr;
}

void IRGenerator::emitBlockItems(SysYParser::BlockContext *ctx) {
  for (auto *item : ctx->blockItem()) {
    if (builder_.getInsertBlock()->hasTerminator()) {
      break;
    }
    visit(item);
  }
}

std::any IRGenerator::visitBlock(SysYParser::BlockContext *ctx) {
  symbols_.enterScope();
  emitBlockItems(ctx);
  symbols_.exitScope();
  return nullptr;
}

std::any IRGenerator::visitAssignStmt(SysYParser::AssignStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  Value *val = emitExp(ctx->exp());
  Value *addr = emitLValAddress(ctx->lVal());
  builder_.createStore(val, addr);
  return nullptr;
}

std::any IRGenerator::visitExpStmt(SysYParser::ExpStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  if (ctx->exp()) {
    emitExp(ctx->exp());
  }
  return nullptr;
}

std::any IRGenerator::visitBlockStmt(SysYParser::BlockStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  return visitBlock(ctx->block());
}

std::any IRGenerator::visitIfStmt(SysYParser::IfStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  Function *fn = builder_.getCurrentFunction();
  bool hasElse = (ctx->ELSE() != nullptr);

  BasicBlock *thenBB = fn->createBasicBlock("if.then");
  BasicBlock *elseBB = hasElse ? fn->createBasicBlock("if.else") : nullptr;
  BasicBlock *mergeBB = fn->createBasicBlock("if.end");

  emitCondBranch(ctx->cond(), thenBB, hasElse ? elseBB : mergeBB);

  builder_.setInsertPoint(thenBB);
  visit(ctx->stmt(0));
  if (!builder_.getInsertBlock()->hasTerminator()) {
    builder_.createBr(mergeBB);
  }

  if (hasElse) {
    builder_.setInsertPoint(elseBB);
    visit(ctx->stmt(1));
    if (!builder_.getInsertBlock()->hasTerminator()) {
      builder_.createBr(mergeBB);
    }
  }

  builder_.setInsertPoint(mergeBB);
  return nullptr;
}

std::any IRGenerator::visitWhileStmt(SysYParser::WhileStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  Function *fn = builder_.getCurrentFunction();

  BasicBlock *condBB = fn->createBasicBlock("while.cond");
  BasicBlock *bodyBB = fn->createBasicBlock("while.body");
  BasicBlock *endBB = fn->createBasicBlock("while.end");

  builder_.createBr(condBB);

  builder_.setInsertPoint(condBB);
  emitCondBranch(ctx->cond(), bodyBB, endBB);

  loopStack_.push_back({condBB, endBB});
  builder_.setInsertPoint(bodyBB);
  visit(ctx->stmt());
  if (!builder_.getInsertBlock()->hasTerminator()) {
    builder_.createBr(condBB);
  }
  loopStack_.pop_back();

  builder_.setInsertPoint(endBB);
  return nullptr;
}

std::any IRGenerator::visitBreakStmt(SysYParser::BreakStmtContext * /*ctx*/) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  assert(!loopStack_.empty());
  builder_.createBr(loopStack_.back().breakTarget);
  return nullptr;
}

std::any
IRGenerator::visitContinueStmt(SysYParser::ContinueStmtContext * /*ctx*/) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  assert(!loopStack_.empty());
  builder_.createBr(loopStack_.back().continueTarget);
  return nullptr;
}

std::any IRGenerator::visitReturnStmt(SysYParser::ReturnStmtContext *ctx) {
  if (builder_.getInsertBlock()->hasTerminator()) {
    return nullptr;
  }
  if (ctx->exp()) {
    Value *val = emitExp(ctx->exp());
    builder_.createRet(val);
  } else {
    builder_.createRet(nullptr);
  }
  return nullptr;
}

Value *IRGenerator::ensureInt1(Value *val) {
  if (val->getType() == module_->getInt1Type()) {
    return val;
  }
  return builder_.createICmp(ICmpInst::Predicate::NE, val,
                             builder_.getInt32(0));
}

Value *IRGenerator::ensureInt32(Value *val) {
  if (val->getType() == module_->getInt32Type()) {
    return val;
  }
  return builder_.createZExt(val, module_->getInt32Type());
}

void IRGenerator::emitCondBranch(SysYParser::CondContext *ctx,
                                 BasicBlock *trueBB, BasicBlock *falseBB) {
  emitLOrBranch(ctx->lOrExp(), trueBB, falseBB);
}

void IRGenerator::emitLOrBranch(SysYParser::LOrExpContext *ctx,
                                BasicBlock *trueBB, BasicBlock *falseBB) {
  if (auto *single = dynamic_cast<SysYParser::SingleLOrExpContext *>(ctx)) {
    emitLAndBranch(single->lAndExp(), trueBB, falseBB);
    return;
  }
  auto *bin = static_cast<SysYParser::BinaryLOrExpContext *>(ctx);
  BasicBlock *rhsBB =
      builder_.getCurrentFunction()->createBasicBlock("lor.rhs");
  emitLOrBranch(bin->lOrExp(), trueBB, rhsBB);
  builder_.setInsertPoint(rhsBB);
  emitLAndBranch(bin->lAndExp(), trueBB, falseBB);
}

void IRGenerator::emitLAndBranch(SysYParser::LAndExpContext *ctx,
                                 BasicBlock *trueBB, BasicBlock *falseBB) {
  if (auto *single = dynamic_cast<SysYParser::SingleLAndExpContext *>(ctx)) {
    Value *val = emitEqExp(single->eqExp());
    builder_.createCondBr(ensureInt1(val), trueBB, falseBB);
    return;
  }
  auto *bin = static_cast<SysYParser::BinaryLAndExpContext *>(ctx);
  BasicBlock *rhsBB =
      builder_.getCurrentFunction()->createBasicBlock("land.rhs");
  emitLAndBranch(bin->lAndExp(), rhsBB, falseBB);
  builder_.setInsertPoint(rhsBB);
  Value *val = emitEqExp(bin->eqExp());
  builder_.createCondBr(ensureInt1(val), trueBB, falseBB);
}

Value *IRGenerator::emitCondAsInt32(SysYParser::CondContext *ctx) {
  // Fast path: no logical && or || operators.
  if (auto *singleOr =
          dynamic_cast<SysYParser::SingleLOrExpContext *>(ctx->lOrExp())) {
    if (auto *singleAnd = dynamic_cast<SysYParser::SingleLAndExpContext *>(
            singleOr->lAndExp())) {
      return emitEqExp(singleAnd->eqExp());
    }
  }
  Function *fn = builder_.getCurrentFunction();
  AllocaInst *tmp = builder_.createEntryAlloca(module_->getInt32Type(), "cond");
  BasicBlock *trueBB = fn->createBasicBlock("cond.true");
  BasicBlock *falseBB = fn->createBasicBlock("cond.false");
  BasicBlock *endBB = fn->createBasicBlock("cond.end");

  emitCondBranch(ctx, trueBB, falseBB);

  builder_.setInsertPoint(trueBB);
  builder_.createStore(builder_.getInt32(1), tmp);
  builder_.createBr(endBB);

  builder_.setInsertPoint(falseBB);
  builder_.createStore(builder_.getInt32(0), tmp);
  builder_.createBr(endBB);

  builder_.setInsertPoint(endBB);
  return builder_.createLoad(tmp);
}

Value *IRGenerator::emitExp(SysYParser::ExpContext *ctx) {
  return emitAddExp(ctx->addExp());
}

Value *IRGenerator::emitEqExp(SysYParser::EqExpContext *ctx) {
  if (auto *single = dynamic_cast<SysYParser::SingleEqExpContext *>(ctx)) {
    return emitRelExp(single->relExp());
  }
  auto *bin = static_cast<SysYParser::BinaryEqExpContext *>(ctx);
  Value *lhs = ensureInt32(emitEqExp(bin->eqExp()));
  Value *rhs = ensureInt32(emitRelExp(bin->relExp()));
  auto pred = bin->EQ() ? ICmpInst::Predicate::EQ : ICmpInst::Predicate::NE;
  return ensureInt32(builder_.createICmp(pred, lhs, rhs));
}

Value *IRGenerator::emitRelExp(SysYParser::RelExpContext *ctx) {
  if (auto *single = dynamic_cast<SysYParser::SingleRelExpContext *>(ctx)) {
    return emitAddExp(single->addExp());
  }
  auto *bin = static_cast<SysYParser::BinaryRelExpContext *>(ctx);
  Value *lhs = ensureInt32(emitRelExp(bin->relExp()));
  Value *rhs = ensureInt32(emitAddExp(bin->addExp()));
  ICmpInst::Predicate pred = ICmpInst::Predicate::SLT;
  if (bin->LT()) {
    pred = ICmpInst::Predicate::SLT;
  } else if (bin->GT()) {
    pred = ICmpInst::Predicate::SGT;
  } else if (bin->LE()) {
    pred = ICmpInst::Predicate::SLE;
  } else {
    pred = ICmpInst::Predicate::SGE;
  }
  return ensureInt32(builder_.createICmp(pred, lhs, rhs));
}

Value *IRGenerator::emitAddExp(SysYParser::AddExpContext *ctx) {
  if (auto *single = dynamic_cast<SysYParser::SingleAddExpContext *>(ctx)) {
    return emitMulExp(single->mulExp());
  }
  auto *bin = static_cast<SysYParser::BinaryAddExpContext *>(ctx);
  Value *lhs = emitAddExp(bin->addExp());
  Value *rhs = emitMulExp(bin->mulExp());
  if (bin->PLUS()) {
    return builder_.createAdd(lhs, rhs);
  }
  return builder_.createSub(lhs, rhs);
}

Value *IRGenerator::emitMulExp(SysYParser::MulExpContext *ctx) {
  if (auto *single = dynamic_cast<SysYParser::SingleMulExpContext *>(ctx)) {
    return emitUnaryExp(single->unaryExp());
  }
  auto *bin = static_cast<SysYParser::BinaryMulExpContext *>(ctx);
  Value *lhs = emitMulExp(bin->mulExp());
  Value *rhs = emitUnaryExp(bin->unaryExp());
  if (bin->MUL()) {
    return builder_.createMul(lhs, rhs);
  }
  if (bin->DIV()) {
    return builder_.createSDiv(lhs, rhs);
  }
  return builder_.createSRem(lhs, rhs);
}

Value *IRGenerator::emitUnaryExp(SysYParser::UnaryExpContext *ctx) {
  if (auto *primary = dynamic_cast<SysYParser::PrimaryUnaryExpContext *>(ctx)) {
    return emitPrimaryExp(primary->primaryExp());
  }
  if (auto *call = dynamic_cast<SysYParser::CallExpContext *>(ctx)) {
    return emitCallExp(call);
  }
  auto *unary = static_cast<SysYParser::UnaryOpExpContext *>(ctx);
  Value *operand = emitUnaryExp(unary->unaryExp());
  auto *op = unary->unaryOp();
  if (op->PLUS()) {
    return operand;
  }
  if (op->MINUS()) {
    if (auto *c = dynamic_cast<ConstantInt *>(operand)) {
      int32_t negated =
          static_cast<int32_t>(-static_cast<uint32_t>(c->getValue()));
      return builder_.getInt32(negated);
    }
    return builder_.createSub(builder_.getInt32(0), operand);
  }
  // Logical NOT ('!').
  if (auto *c = dynamic_cast<ConstantInt *>(operand)) {
    return builder_.getInt32(c->getValue() == 0 ? 1 : 0);
  }
  Value *cmp = builder_.createICmp(ICmpInst::Predicate::EQ, operand,
                                   builder_.getInt32(0));
  return builder_.createZExt(cmp, module_->getInt32Type());
}

Value *IRGenerator::emitPrimaryExp(SysYParser::PrimaryExpContext *ctx) {
  if (auto *paren = dynamic_cast<SysYParser::ParenExpContext *>(ctx)) {
    return emitCondAsInt32(paren->cond());
  }
  if (auto *lval = dynamic_cast<SysYParser::LValExpContext *>(ctx)) {
    return emitLValValue(lval->lVal());
  }
  auto *num = static_cast<SysYParser::NumberExpContext *>(ctx);
  return builder_.getInt32(
      parseIntLiteral(num->number()->INTEGER_CONST()->getText()));
}

Value *IRGenerator::emitCallExp(SysYParser::CallExpContext *ctx) {
  std::string name = ctx->IDENT()->getText();

  // Map SysY timing macros starttime()/stoptime() to sylib functions.
  if (name == "starttime" || name == "stoptime") {
    std::string target =
        (name == "starttime") ? "_sysy_starttime" : "_sysy_stoptime";
    Function *callee = symbols_.lookupFunction(target);
    assert(callee != nullptr);
    int32_t line = static_cast<int32_t>(ctx->getStart()->getLine());
    return builder_.createCall(callee, {builder_.getInt32(line)});
  }

  Function *callee = symbols_.lookupFunction(name);
  if (!callee) {
    throw std::runtime_error("Undefined function: " + name);
  }

  std::vector<Value *> args;
  if (ctx->funcRParams()) {
    for (auto *argCtx : ctx->funcRParams()->funcRParam()) {
      if (auto *expArg = dynamic_cast<SysYParser::ExpArgContext *>(argCtx)) {
        args.push_back(emitExp(expArg->exp()));
      } else {
        auto *strArg = static_cast<SysYParser::StringArgContext *>(argCtx);
        args.push_back(emitStringLiteral(strArg->STRING_CONST()->getText()));
      }
    }
  }
  return builder_.createCall(callee, args);
}

Value *IRGenerator::emitLValAddress(SysYParser::LValContext *ctx) {
  std::string name = ctx->IDENT()->getText();
  const Symbol *sym = symbols_.lookupVariable(name);
  if (!sym || !sym->address) {
    throw std::runtime_error("Undefined or non-addressable variable: " + name);
  }
  if (!sym->isArray()) {
    return sym->address;
  }

  std::vector<Value *> indices;
  if (!sym->isArrayParam) {
    indices.push_back(builder_.getInt32(0));
  }
  for (auto *idxExp : ctx->exp()) {
    indices.push_back(emitExp(idxExp));
  }
  return builder_.createGEP(sym->address, indices, /*inBounds=*/true);
}

Value *IRGenerator::emitLValValue(SysYParser::LValContext *ctx) {
  std::string name = ctx->IDENT()->getText();
  const Symbol *sym = symbols_.lookupVariable(name);
  if (!sym) {
    throw std::runtime_error("Undefined variable: " + name);
  }

  if (!sym->isArray()) {
    if (sym->isConst && !sym->constValues.empty()) {
      return builder_.getInt32(sym->constValues[0]);
    }
    return builder_.createLoad(sym->address);
  }

  const auto &idxExps = ctx->exp();
  std::size_t numIdx = idxExps.size();
  std::vector<Value *> idxVals;
  idxVals.reserve(numIdx);
  for (auto *idxExp : idxExps) {
    idxVals.push_back(emitExp(idxExp));
  }

  // Full indexing to an i32 element.
  if (numIdx == sym->dims.size()) {
    // Compile-time fold constant array lookup when all indices are constants.
    if (sym->isConst && !sym->constValues.empty()) {
      bool allConst = true;
      std::size_t flatIdx = 0;
      for (std::size_t i = 0; i < numIdx; ++i) {
        auto *c = dynamic_cast<ConstantInt *>(idxVals[i]);
        if (!c || c->getValue() < 0 ||
            static_cast<std::size_t>(c->getValue()) >= sym->dims[i]) {
          allConst = false;
          break;
        }
        flatIdx =
            flatIdx * sym->dims[i] + static_cast<std::size_t>(c->getValue());
      }
      if (allConst && flatIdx < sym->constValues.size()) {
        return builder_.getInt32(sym->constValues[flatIdx]);
      }
    }

    std::vector<Value *> gepIndices;
    if (!sym->isArrayParam) {
      gepIndices.push_back(builder_.getInt32(0));
    }
    gepIndices.insert(gepIndices.end(), idxVals.begin(), idxVals.end());
    Value *elemPtr =
        builder_.createGEP(sym->address, gepIndices, /*inBounds=*/true);
    return builder_.createLoad(elemPtr);
  }

  // Partial indexing (or bare array name): decay to pointer to sub-element.
  if (sym->isArrayParam && numIdx == 0) {
    return sym->address;
  }
  std::vector<Value *> gepIndices;
  if (!sym->isArrayParam) {
    gepIndices.push_back(builder_.getInt32(0));
  }
  gepIndices.insert(gepIndices.end(), idxVals.begin(), idxVals.end());
  gepIndices.push_back(builder_.getInt32(0));
  return builder_.createGEP(sym->address, gepIndices, /*inBounds=*/true);
}

Value *IRGenerator::emitStringLiteral(const std::string &rawLiteral) {
  std::string bytes = unescapeStringLiteral(rawLiteral);
  ConstantString *strConst = module_->getConstantString(bytes);
  GlobalVariable *gv = module_->createGlobalVariable(
      strConst->getType(), nextStringName(), strConst, /*isConst=*/true,
      /*isPrivate=*/true);
  return builder_.createGEP(gv, {builder_.getInt32(0), builder_.getInt32(0)},
                            /*inBounds=*/true);
}

} // namespace sysy
