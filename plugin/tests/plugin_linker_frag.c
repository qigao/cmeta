#include "plugin_linker_fixture.h"
#include <cmeta/plugin_linker.h>

int plugin_linker_triple(int value) {
    return value * 3;
}

#if CMETA_PLUGIN_HAS_LINKER_EXPORTS
#define LINKER_FRAG_EXPORTS(X) \
    X(function, plugin_linker_triple, PLUGIN_LINKER_EXPORT_TRIPLE, \
      PLUGIN_LINKER_CONTRACT, PLUGIN_LINKER_CONTRACT_VERSION, 1u)

CMETA_PLUGIN_EXPORT_FRAGMENT(plugin_linker_frag_math, LINKER_FRAG_EXPORTS);
#endif
