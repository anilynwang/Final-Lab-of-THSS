parser grammar SysYParser;

options {
  tokenVocab = SysYLexer;
}

program: compUnit EOF;

compUnit: (decl | funcDef)+;

decl: constDecl | varDecl;

constDecl: CONST bType constDef (COMMA constDef)* SEMICOLON;

bType: INT;

constDef: IDENT (L_BRACKT constExp R_BRACKT)* ASSIGN constInitVal;

constInitVal
    : constExp                                              # scalarConstInitVal
    | L_BRACE (constInitVal (COMMA constInitVal)*)? R_BRACE # listConstInitVal
    ;

varDecl: bType varDef (COMMA varDef)* SEMICOLON;

varDef
    : IDENT (L_BRACKT constExp R_BRACKT)*                   # uninitVarDef
    | IDENT (L_BRACKT constExp R_BRACKT)* ASSIGN initVal    # initVarDef
    ;

initVal
    : exp                                                   # scalarInitVal
    | L_BRACE (initVal (COMMA initVal)*)? R_BRACE           # listInitVal
    ;

funcDef: funcType IDENT L_PAREN funcFParams? R_PAREN block;

funcType: VOID | INT;

funcFParams: funcFParam (COMMA funcFParam)*;

funcFParam: bType IDENT (L_BRACKT R_BRACKT (L_BRACKT exp R_BRACKT)*)?;

block: L_BRACE blockItem* R_BRACE;

blockItem: decl | stmt;

stmt
    : lVal ASSIGN exp SEMICOLON                             # assignStmt
    | exp? SEMICOLON                                        # expStmt
    | block                                                 # blockStmt
    | IF L_PAREN cond R_PAREN stmt (ELSE stmt)?             # ifStmt
    | WHILE L_PAREN cond R_PAREN stmt                       # whileStmt
    | BREAK SEMICOLON                                       # breakStmt
    | CONTINUE SEMICOLON                                    # continueStmt
    | RETURN exp? SEMICOLON                                 # returnStmt
    ;

exp: addExp;

cond: lOrExp;

lVal: IDENT (L_BRACKT exp R_BRACKT)*;

primaryExp
    : L_PAREN cond R_PAREN                                  # parenExp
    | lVal                                                  # lValExp
    | number                                                # numberExp
    ;

number: INTEGER_CONST;

unaryExp
    : primaryExp                                            # primaryUnaryExp
    | IDENT L_PAREN funcRParams? R_PAREN                    # callExp
    | unaryOp unaryExp                                      # unaryOpExp
    ;

unaryOp: PLUS | MINUS | NOT;

funcRParams: funcRParam (COMMA funcRParam)*;

funcRParam
    : exp                                                   # expArg
    | STRING_CONST                                          # stringArg
    ;

mulExp
    : unaryExp                                              # singleMulExp
    | mulExp (MUL | DIV | MOD) unaryExp                     # binaryMulExp
    ;

addExp
    : mulExp                                                # singleAddExp
    | addExp (PLUS | MINUS) mulExp                          # binaryAddExp
    ;

relExp
    : addExp                                                # singleRelExp
    | relExp (LT | GT | LE | GE) addExp                     # binaryRelExp
    ;

eqExp
    : relExp                                                # singleEqExp
    | eqExp (EQ | NEQ) relExp                               # binaryEqExp
    ;

lAndExp
    : eqExp                                                 # singleLAndExp
    | lAndExp AND eqExp                                     # binaryLAndExp
    ;

lOrExp
    : lAndExp                                               # singleLOrExp
    | lOrExp OR lAndExp                                     # binaryLOrExp
    ;

constExp: addExp;
