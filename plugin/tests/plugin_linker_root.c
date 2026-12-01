#include "plugin_linker_fixture.h"
#include <cmeta/plugin_linker.h>

#if CMETA_PLUGIN_HAS_LINKER_EXPORTS
CMETA_PLUGIN_DECLARE_LINKER(
    plugin_linker_root,
    PLUGIN_LINKER_ID,
    (1u, 0u, 0u),
    1u,
    CMETA_PLUGIN_PASSIVE());
#else
#define LINKER_FALLBACK_EXPORTS(X) \
    X(function, plugin_linker_triple, PLUGIN_LINKER_EXPORT_TRIPLE, \
      PLUGIN_LINKER_CONTRACT, PLUGIN_LINKER_CONTRACT_VERSION, 1u)
CMETA_PLUGIN_DECLARE(
    plugin_linker_root,
    PLUGIN_LINKER_ID,
    (1u, 0u, 0u),
    LINKER_FALLBACK_EXPORTS,
    CMETA_PLUGIN_PASSIVE());
#endif
