/* Simulate Windows/COM headers defining `interface` before Plugin headers. */
#define interface struct
#include <cmeta/plugin_scope.h>
#include <cmeta/plugin_linker.h>
#undef interface

#include "plugin_linker_fixture.h"
#include "tinytest.hpp"

namespace {
int cpp_plugin_double(int x) { return x * 2; }
FunctionInvokeDeclAsAbi(
    value, int, &cmeta_type_int, CMETA_ABI_SCALAR, cpp_plugin_double,
    (int, x, CMETA_PARAM_IN, &cmeta_type_int, CMETA_ABI_SCALAR));

constexpr cmeta_plugin_export_value kCompileTimeFnValue =
    CMETA_PLUGIN_DECL_VALUE_function(cpp_plugin_double);
static_assert(kCompileTimeFnValue.function.context == nullptr,
              "C++17 function export value must be constexpr-constructible");
static_assert(CMETA_PLUGIN_DECL_NONNEG(1u) && CMETA_PLUGIN_DECL_NONNEG(0),
              "Signed and unsigned nonnegativity checks must be constexpr");
}  // namespace

spec("Plugin C++17 scope guard and header hygiene") {
    it("manages single-owner plugin_lease_scope across move and close") {
        const cmeta_plugin_registry_config config = {1u};
        cmeta_plugin_registry registry = {nullptr};
        cmeta_plugin_ref ref = {0u, 0u};
        cmeta_plugin_lifecycle_info info = {};
        bool quiet = false;

        check_equal(cmeta_plugin_registry_init(&registry, &config),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_load(
                        &registry, PLUGIN_LINKER_FIXTURE_PATH, &ref),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_start(&registry, ref),
                    CMETA_PLUGIN_OK);

        {
            salts::plugin_lease_scope first;
            check_false(static_cast<bool>(first));
            check_equal(first.acquire(registry, ref), CMETA_PLUGIN_OK);
            check_true(static_cast<bool>(first));
            check_true(first.manifest() != nullptr);
            check_equal(first.acquire(registry, ref),
                        CMETA_PLUGIN_INVALID_STATE);

            salts::plugin_lease_scope moved(std::move(first));
            check_false(static_cast<bool>(first));
            check_true(static_cast<bool>(moved));
            check_equal(cmeta_plugin_registry_get_lifecycle(
                            &registry, ref, &info),
                        CMETA_PLUGIN_OK);
            check_equal(info.active_leases, static_cast<size_t>(1u));
            check_equal(moved.close(), CMETA_PLUGIN_OK);
            check_equal(moved.close(), CMETA_PLUGIN_OK);
        }

        check_equal(cmeta_plugin_registry_get_lifecycle(&registry, ref, &info),
                    CMETA_PLUGIN_OK);
        check_equal(info.active_leases, static_cast<size_t>(0u));
        check_equal(cmeta_plugin_registry_request_stop(&registry, ref),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_poll_quiescent(&registry, ref, &quiet),
                    CMETA_PLUGIN_OK);
        check_true(quiet);
        check_equal(cmeta_plugin_registry_unload(&registry, ref),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_destroy(&registry),
                    CMETA_PLUGIN_OK);
    }
}
