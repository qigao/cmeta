/* Original PluginRegistry path validator against standalone Core. */
#include <cmeta/plugin.h>
#include <core/vstr.h>
#include "tinytest.h"

#include <string.h>

suite("Plugin UTF-8 path admission") {
    it("rejects empty, overlong, and malformed UTF-8 paths before native open") {
        cmeta_plugin_registry registry = {0};
        cmeta_plugin_registry_config config = {2u};
        cmeta_plugin_ref ref = {0};
        char too_long[CMETA_PLUGIN_PATH_MAX + 2u];
        const char *const invalid[] = {
            "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
            "\xe0\x80\xaf", "\xf0\x8f\xbf\xbf", "\xe6\x97", "\x80"
        };
        size_t i;

        check_true(vstr_utf8_valid(vstr_from_buf("\xe6\x97\xa5", 3u)) != 0);
        check_equal(vstr_utf8_valid(vstr_from_buf("\xed\xa0\x80", 3u)), 0);
        check_equal(cmeta_plugin_registry_init(&registry, &config),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_load(&registry, "", &ref),
                    CMETA_PLUGIN_INVALID_ARGUMENT);
        check_equal(cmeta_plugin_registry_load(&registry, NULL, &ref),
                    CMETA_PLUGIN_INVALID_ARGUMENT);
        for (i = 0u; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
            ref = (cmeta_plugin_ref){42u, 42u};
            check_equal(cmeta_plugin_registry_load(&registry, invalid[i], &ref),
                        CMETA_PLUGIN_INVALID_ARGUMENT);
            check_false(cmeta_plugin_ref_valid(ref));
        }
        check_equal(cmeta_plugin_registry_load(
                        &registry, "m6-nonexistent-plugin-xyz.so", &ref),
                    CMETA_PLUGIN_LOAD_FAILED);
        check_equal(cmeta_plugin_registry_load(
                        &registry, "m6-\xe6\x97\xa5-\xf0\x9f\x8e\x89.so", &ref),
                    CMETA_PLUGIN_LOAD_FAILED);
        memset(too_long, 'a', sizeof(too_long));
        too_long[CMETA_PLUGIN_PATH_MAX + 1u] = '\0';
        check_equal(cmeta_plugin_registry_load(&registry, too_long, &ref),
                    CMETA_PLUGIN_INVALID_ARGUMENT);
        check_equal(cmeta_plugin_registry_count(&registry), (size_t)0u);
        check_equal(cmeta_plugin_registry_destroy(&registry), CMETA_PLUGIN_OK);
    }
}
