
// Generated from SysYParser.g4 by ANTLR 4.13.1

#pragma once


#include "antlr4-runtime.h"
#include "SysYParser.h"



/**
 * This class defines an abstract visitor for a parse tree
 * produced by SysYParser.
 */
class  SysYParserVisitor : public antlr4::tree::AbstractParseTreeVisitor {
public:

  /**
   * Visit parse trees produced by SysYParser.
   */
    virtual std::any visitProgram(SysYParser::ProgramContext *context) = 0;

    virtual std::any visitCompUnit(SysYParser::CompUnitContext *context) = 0;

    virtual std::any visitDecl(SysYParser::DeclContext *context) = 0;

    virtual std::any visitConstDecl(SysYParser::ConstDeclContext *context) = 0;

    virtual std::any visitBType(SysYParser::BTypeContext *context) = 0;

    virtual std::any visitConstDef(SysYParser::ConstDefContext *context) = 0;

    virtual std::any visitScalarConstInitVal(SysYParser::ScalarConstInitValContext *context) = 0;

    virtual std::any visitListConstInitVal(SysYParser::ListConstInitValContext *context) = 0;

    virtual std::any visitVarDecl(SysYParser::VarDeclContext *context) = 0;

    virtual std::any visitUninitVarDef(SysYParser::UninitVarDefContext *context) = 0;

    virtual std::any visitInitVarDef(SysYParser::InitVarDefContext *context) = 0;

    virtual std::any visitScalarInitVal(SysYParser::ScalarInitValContext *context) = 0;

    virtual std::any visitListInitVal(SysYParser::ListInitValContext *context) = 0;

    virtual std::any visitFuncDef(SysYParser::FuncDefContext *context) = 0;

    virtual std::any visitFuncType(SysYParser::FuncTypeContext *context) = 0;

    virtual std::any visitFuncFParams(SysYParser::FuncFParamsContext *context) = 0;

    virtual std::any visitFuncFParam(SysYParser::FuncFParamContext *context) = 0;

    virtual std::any visitBlock(SysYParser::BlockContext *context) = 0;

    virtual std::any visitBlockItem(SysYParser::BlockItemContext *context) = 0;

    virtual std::any visitAssignStmt(SysYParser::AssignStmtContext *context) = 0;

    virtual std::any visitExpStmt(SysYParser::ExpStmtContext *context) = 0;

    virtual std::any visitBlockStmt(SysYParser::BlockStmtContext *context) = 0;

    virtual std::any visitIfStmt(SysYParser::IfStmtContext *context) = 0;

    virtual std::any visitWhileStmt(SysYParser::WhileStmtContext *context) = 0;

    virtual std::any visitBreakStmt(SysYParser::BreakStmtContext *context) = 0;

    virtual std::any visitContinueStmt(SysYParser::ContinueStmtContext *context) = 0;

    virtual std::any visitReturnStmt(SysYParser::ReturnStmtContext *context) = 0;

    virtual std::any visitExp(SysYParser::ExpContext *context) = 0;

    virtual std::any visitCond(SysYParser::CondContext *context) = 0;

    virtual std::any visitLVal(SysYParser::LValContext *context) = 0;

    virtual std::any visitParenExp(SysYParser::ParenExpContext *context) = 0;

    virtual std::any visitLValExp(SysYParser::LValExpContext *context) = 0;

    virtual std::any visitNumberExp(SysYParser::NumberExpContext *context) = 0;

    virtual std::any visitNumber(SysYParser::NumberContext *context) = 0;

    virtual std::any visitPrimaryUnaryExp(SysYParser::PrimaryUnaryExpContext *context) = 0;

    virtual std::any visitCallExp(SysYParser::CallExpContext *context) = 0;

    virtual std::any visitUnaryOpExp(SysYParser::UnaryOpExpContext *context) = 0;

    virtual std::any visitUnaryOp(SysYParser::UnaryOpContext *context) = 0;

    virtual std::any visitFuncRParams(SysYParser::FuncRParamsContext *context) = 0;

    virtual std::any visitExpArg(SysYParser::ExpArgContext *context) = 0;

    virtual std::any visitStringArg(SysYParser::StringArgContext *context) = 0;

    virtual std::any visitBinaryMulExp(SysYParser::BinaryMulExpContext *context) = 0;

    virtual std::any visitSingleMulExp(SysYParser::SingleMulExpContext *context) = 0;

    virtual std::any visitBinaryAddExp(SysYParser::BinaryAddExpContext *context) = 0;

    virtual std::any visitSingleAddExp(SysYParser::SingleAddExpContext *context) = 0;

    virtual std::any visitBinaryRelExp(SysYParser::BinaryRelExpContext *context) = 0;

    virtual std::any visitSingleRelExp(SysYParser::SingleRelExpContext *context) = 0;

    virtual std::any visitBinaryEqExp(SysYParser::BinaryEqExpContext *context) = 0;

    virtual std::any visitSingleEqExp(SysYParser::SingleEqExpContext *context) = 0;

    virtual std::any visitBinaryLAndExp(SysYParser::BinaryLAndExpContext *context) = 0;

    virtual std::any visitSingleLAndExp(SysYParser::SingleLAndExpContext *context) = 0;

    virtual std::any visitSingleLOrExp(SysYParser::SingleLOrExpContext *context) = 0;

    virtual std::any visitBinaryLOrExp(SysYParser::BinaryLOrExpContext *context) = 0;

    virtual std::any visitConstExp(SysYParser::ConstExpContext *context) = 0;


};

