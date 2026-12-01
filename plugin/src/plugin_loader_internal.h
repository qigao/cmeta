#ifndef CMETA_PLUGIN_LOADER_INTERNAL_H
#define CMETA_PLUGIN_LOADER_INTERNAL_H

#include <cmeta/plugin.h>

typedef struct cmeta_plugin_library {
    void *handle;
} cmeta_plugin_library;

#ifdef CMETA_ATTR_HIDDEN
#define CMETA_PLUGIN_INTERNAL_LOCAL CMETA_ATTR_HIDDEN
#else
#define CMETA_PLUGIN_INTERNAL_LOCAL
#endif

CMETA_PLUGIN_INTERNAL_LOCAL cmeta_plugin_status cmeta_plugin_platform_open(
    const char *path,
    cmeta_plugin_library *out_library,
    cmeta_plugin_query_fn *out_query);

CMETA_PLUGIN_INTERNAL_LOCAL cmeta_plugin_status cmeta_plugin_platform_close(
    cmeta_plugin_library *library);

#endif /* CMETA_PLUGIN_LOADER_INTERNAL_H */
