// libjbc.h - PS4 Jailbreak & Sandbox Escape Helper
// Supports firmware-agnostic GoldHEN SDK syscall 500 (FW 5.05-14.05+) with legacy libjbc.prx fallback
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <orbis/libkernel.h>

#ifdef __cplusplus
extern "C" {
#endif

// Legacy libjbc credential structure
struct jbc_cred {
    uint64_t uid;
    uint64_t rgid;
    uint64_t svuid;
    uint64_t svgid;
    uint64_t cr_groups[16];
    uint64_t cr_ngroups;
    uint64_t cr_prison;
    uint64_t authid;
    uint64_t caps0;
    uint64_t caps1;
    uint64_t attrs[4];
};

// Function pointer types
typedef int (*jbc_get_cred_t)(struct jbc_cred*);
typedef int (*jbc_jailbreak_cred_t)(struct jbc_cred*);
typedef int (*jbc_set_cred_t)(const struct jbc_cred*);

// Global function pointers (initialized by jbc_init)
extern jbc_get_cred_t jbc_get_cred;
extern jbc_jailbreak_cred_t jbc_jailbreak_cred;
extern jbc_set_cred_t jbc_set_cred;

// Initialize legacy libjbc.prx (loads the module and resolves symbols)
int jbc_init();

// Escape PS4 sandbox: tries GoldHEN syscall 500 first (works on FW 5.05-12.52-14.05+),
// then falls back to legacy libjbc.prx on non-GoldHEN environments.
// Returns 0 on success, negative error code if sandboxed.
int jbc_escape_sandbox();

// Cleanly restore original process credentials before exit (no-op if not elevated).
void jbc_restore_sandbox();

// Returns true if real root filesystem (/user/appmeta or /user) is accessible.
bool jbc_is_sandbox_escaped();

// Returns human-readable method: "goldhen_sdk", "libjbc", "pre_escaped", or "sandboxed".
const char* jbc_get_method();

#ifdef __cplusplus
}
#endif
