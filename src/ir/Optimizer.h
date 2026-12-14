#ifndef SYSY_IR_OPTIMIZER_H
#define SYSY_IR_OPTIMIZER_H

#include "ir/Module.h"

namespace sysy {

class Optimizer {
public:
  void run(Module &module);

private:
  bool optimizeFunction(Module &module, Function &fn);
};

} // namespace sysy

#endif // SYSY_IR_OPTIMIZER_H
