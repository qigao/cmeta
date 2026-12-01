#ifndef PLUGIN_LINKER_FIXTURE_H
#define PLUGIN_LINKER_FIXTURE_H

#include <cmeta/invoke_decl.h>

#define PLUGIN_LINKER_ID "test.plugin.linker"
#define PLUGIN_LINKER_EXPORT_TRIPLE "math.triple"
#define PLUGIN_LINKER_CONTRACT "test.math"
#define PLUGIN_LINKER_CONTRACT_VERSION 1u

FunctionInvokeDecl(value, int, plugin_linker_triple, (int, value, CMETA_PARAM_IN));

#endif /* PLUGIN_LINKER_FIXTURE_H */
