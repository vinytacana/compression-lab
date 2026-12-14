#include "compression_lab/status.h"
#include "compression_lab/version.h"

#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond)                                                         \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures += 1;                                                       \
        }                                                                        \
    } while (0)

static int test_version_api(void) {
    int failures = 0;

    const char *ver = clab_version_string();
    TEST_CHECK(ver != NULL);
    if (ver != NULL) {
        TEST_CHECK(strcmp(ver, COMPRESSION_LAB_VERSION_STRING) == 0);
        TEST_CHECK(strlen(ver) > 0U);
    }

    TEST_CHECK(clab_version_major() == COMPRESSION_LAB_VERSION_MAJOR);
    TEST_CHECK(clab_version_minor() == COMPRESSION_LAB_VERSION_MINOR);
    TEST_CHECK(clab_version_patch() == COMPRESSION_LAB_VERSION_PATCH);
    char numeric[64];
    int count = snprintf(numeric, sizeof numeric, "%d.%d.%d", clab_version_major(),
                         clab_version_minor(), clab_version_patch());
    TEST_CHECK(count > 0 && (size_t)count < sizeof numeric);
    if (ver != NULL) TEST_CHECK(strcmp(ver, numeric) == 0);
    TEST_CHECK(strcmp(numeric, "1.0.0") == 0);

    return failures;
}

static int test_status_api(void) {
    int failures = 0;

    const clab_status_t statuses[] = {
        CLAB_STATUS_OK,
        CLAB_STATUS_INVALID_ARGUMENT,
        CLAB_STATUS_MALFORMED_INPUT,
        CLAB_STATUS_RESOURCE_LIMIT,
        CLAB_STATUS_IO_ERROR,
        CLAB_STATUS_INTERNAL_ERROR,
        CLAB_STATUS_UNSUPPORTED
    };

    const int expected_exits[] = {
        CLAB_EXIT_SUCCESS,
        CLAB_EXIT_USAGE,
        CLAB_EXIT_MALFORMED,
        CLAB_EXIT_RESOURCE_LIMIT,
        CLAB_EXIT_INTERNAL,
        CLAB_EXIT_INTERNAL,
        CLAB_EXIT_USAGE
    };

    const size_t count = sizeof(statuses) / sizeof(statuses[0]);
    for (size_t i = 0U; i < count; ++i) {
        const char *msg = clab_status_string(statuses[i]);
        TEST_CHECK(msg != NULL);
        if (msg != NULL) {
            TEST_CHECK(strlen(msg) > 0U);
        }
        TEST_CHECK(clab_status_to_exit_code(statuses[i]) == expected_exits[i]);
    }

    TEST_CHECK(strcmp(clab_status_string(CLAB_STATUS_OK), "ok") == 0);

    const clab_status_t unknown_status = (clab_status_t)999;
    const char *unknown_msg = clab_status_string(unknown_status);
    TEST_CHECK(unknown_msg != NULL);
    if (unknown_msg != NULL) {
        TEST_CHECK(strcmp(unknown_msg, "unknown status") == 0);
    }
    TEST_CHECK(clab_status_to_exit_code(unknown_status) == CLAB_EXIT_INTERNAL);

    return failures;
}

int main(void) {
    int failures = 0;
    failures += test_version_api();
    failures += test_status_api();

    if (failures != 0) {
        fprintf(stderr, "test_core_smoke: %d check(s) failed\n", failures);
        return 1;
    }

    printf("test_core_smoke: all checks passed\n");
    return 0;
}
