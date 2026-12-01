#include "plugin_linker_fixture.h"
#include <cmeta/plugin_scope.h>
#include <cmeta/plugin_linker.h>
#include "tinytest.h"

static cmeta_plugin_status invoke_triple_in_lease(
    const cmeta_plugin_manifest *manifest,
    void *context) {
    const cmeta_plugin_export *entry = NULL;
    int input = 14;
    int output = 0;
    void *args[] = {&input};
    int *caller_out = (int *)context;

    if (cmeta_plugin_manifest_find_export(
            manifest, PLUGIN_LINKER_EXPORT_TRIPLE, &entry) != CMETA_PLUGIN_OK)
        return CMETA_PLUGIN_UNKNOWN_EXPORT;
    if (cmeta_plugin_export_require_function(
            entry, PLUGIN_LINKER_CONTRACT,
            PLUGIN_LINKER_CONTRACT_VERSION, 1u) != CMETA_PLUGIN_OK)
        return CMETA_PLUGIN_INCOMPATIBLE_CONTRACT;
    if (!entry->value.function.invoke(
            entry->value.function.context, &output, args, 1u))
        return CMETA_PLUGIN_INVALID_STATE;
    *caller_out = output;
    return CMETA_PLUGIN_OK;
}

suite("Plugin manifest ABI, scope cleanup, and linker discovery") {
    it("prioritizes UNSUPPORTED_ABI over struct_size mismatch once abi_version is readable") {
        cmeta_plugin_manifest foreign = {0};

        foreign.struct_size = 4u;
        foreign.abi_version = CMETA_PLUGIN_ABI_VERSION + 1u;
        check_equal(cmeta_plugin_manifest_validate(&foreign),
                    CMETA_PLUGIN_INVALID_MANIFEST);

        foreign.struct_size =
            (uint32_t)(offsetof(cmeta_plugin_manifest, abi_version) +
                       sizeof(foreign.abi_version));
        foreign.abi_version = CMETA_PLUGIN_ABI_VERSION + 1u;
        check_equal(cmeta_plugin_manifest_validate(&foreign),
                    CMETA_PLUGIN_UNSUPPORTED_ABI);

        foreign.struct_size = CMETA_PLUGIN_MANIFEST_SIZE + 16u;
        foreign.abi_version = CMETA_PLUGIN_ABI_VERSION - 1u;
        check_equal(cmeta_plugin_manifest_validate(&foreign),
                    CMETA_PLUGIN_UNSUPPORTED_ABI);

        foreign.abi_version = CMETA_PLUGIN_ABI_VERSION;
        check_equal(cmeta_plugin_manifest_validate(&foreign),
                    CMETA_PLUGIN_INVALID_MANIFEST);
    }

    it("rejects invalid leases in cmeta_plugin_cleanup_arm and loads linker-assembled DSOs") {
        const cmeta_plugin_registry_config config = {2u};
        cmeta_plugin_registry uninit_reg = {0};
        cmeta_plugin_registry registry = {0};
        cmeta_plugin_lease invalid_lease = {0};
        cmeta_plugin_lease live_lease = {0};
        cmeta_plugin_cleanup_lease cleanup_owner = {0};
        cmeta_cleanup obligation = CMETA_CLEANUP_INIT;
        const cmeta_plugin_manifest *manifest = NULL;
        cmeta_plugin_ref ref = {0};
        bool quiet = false;
        int computed = 0;

        cleanup_owner.registry = &uninit_reg;
        cleanup_owner.lease = &invalid_lease;
        check_equal(cmeta_plugin_cleanup_arm(&obligation, &cleanup_owner),
                    CMETA_INVALID_ARGUMENT);

        check_equal(cmeta_plugin_registry_init(&registry, &config),
                    CMETA_PLUGIN_OK);
        cleanup_owner.registry = &registry;
        check_equal(cmeta_plugin_cleanup_arm(&obligation, &cleanup_owner),
                    CMETA_INVALID_ARGUMENT);

        check_equal(cmeta_plugin_registry_load(
                        &registry, PLUGIN_LINKER_FIXTURE_PATH, &ref),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_registry_start(&registry, ref),
                    CMETA_PLUGIN_OK);
        check_equal(cmeta_plugin_with_lease(
                        &registry, ref, invoke_triple_in_lease, &computed),
                    CMETA_PLUGIN_OK);
        check_equal(computed, 42);

        check_equal(cmeta_plugin_registry_acquire(
                        &registry, ref, &live_lease, &manifest),
                    CMETA_PLUGIN_OK);
        check_not_null(manifest);
        cleanup_owner.lease = &live_lease;
        check_equal(cmeta_plugin_cleanup_arm(&obligation, &cleanup_owner),
                    CMETA_OK);
        cmeta_cleanup_run(&obligation);
        check_false(cmeta_plugin_lease_valid(live_lease));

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
