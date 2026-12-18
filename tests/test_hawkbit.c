#include <stdio.h>
#include <string.h>
#include "hawkbit.h"
#include "utilities.h"

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond, msg) \
    do { \
        tests_run++; \
        if (!(cond)) { \
            printf("[FAIL] %s (line %d)\n", msg, __LINE__); \
            tests_failed++; \
        } else { \
            printf("[ OK ] %s\n", msg); \
        } \
    } while (0)

/************** hawkbit_extract_action_id ****************/

static void test_extract_action_id_valid(void)
{
    long action_id = 0;
    RetStatus status = hawkbit_extract_action_id(
        "https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/deploymentBase/42",
        &action_id);

    CHECK(status == STATUS_OK, "valid URL -> STATUS_OK");
    CHECK(action_id == 42, "valid URL -> action_id == 42");
}

static void test_extract_action_id_with_query_params(void)
{
    long action_id = 0;
    RetStatus status = hawkbit_extract_action_id(
        "https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/deploymentBase/123?c=abc",
        &action_id);

    CHECK(status == STATUS_OK, "URL with parameters -> STATUS_OK");
    CHECK(action_id == 123, "URL with parameters -> action_id == 123");
}

static void test_extract_action_id_malformed(void)
{
    long action_id = -1;
    RetStatus status = hawkbit_extract_action_id("No-valid-url", &action_id);

    CHECK(status == STATUS_NOK, "invalid URL -> STATUS_NOK");
}

static void test_extract_action_id_missing_segment(void)
{
    long action_id = -1;
    RetStatus status = hawkbit_extract_action_id(
        "https://host/DEFAULT/controller/v1/deploymentBase/42",
        &action_id);

    CHECK(status == STATUS_NOK, "URL with a missing segment -> STATUS_NOK");
}

/************** hawkbit_has_update ****************/

static void test_hawkbit_has_update_with_valid_href(void)
{
    static const char *json_with_update =
    "{"
        "\"config\":{\"polling\":{\"sleep\":\"00:00:30\"}},"
        "\"_links\":{"
            "\"deploymentBase\":{"
                "\"href\":\"https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/deploymentBase/42\""
            "}"
        "}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_with_update, href_out, sizeof(href_out));

    CHECK(status == STATUS_OK, "valid href -> STATUS_OK");
    CHECK(strcmp(href_out, "https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/deploymentBase/42") == 0,
          "correct href extracted");
}

static void test_hawkbit_has_update_without_links_object(void)
{
    static const char *json_without_links =
    "{"
        "\"config\":{\"polling\":{\"sleep\":\"00:00:30\"}}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_without_links, href_out, sizeof(href_out));

    CHECK(status == STATUS_NOK, "JSON without _links -> STATUS_NOK");
}

static void test_hawkbit_has_update_links_without_deploymentBase(void)
{
    static const char *json_links_without_deploymentBase =
    "{"
        "\"config\":{\"polling\":{\"sleep\":\"00:00:30\"}},"
        "\"_links\":{"
            "\"configData\":{"
                "\"href\":\"https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/configData\""
            "}"
        "}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_links_without_deploymentBase, href_out, sizeof(href_out));

    CHECK(status == STATUS_NOK, "_links without deploymentBase -> STATUS_NOK");
}

static void test_hawkbit_has_update_without_href(void)
{
    static const char *json_deploymentBase_without_href =
    "{"
        "\"_links\":{"
            "\"deploymentBase\":{}"
        "}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_deploymentBase_without_href, href_out, sizeof(href_out));

    CHECK(status == STATUS_NOK, "JSON without href -> STATUS_NOK");
}

static void test_hawkbit_has_update_href_not_string(void)
{
    static const char *json_href_not_string =
    "{"
        "\"_links\":{"
            "\"deploymentBase\":{"
                "\"href\":42"
            "}"
        "}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_href_not_string, href_out, sizeof(href_out));

    CHECK(status == STATUS_NOK, "href is not a string -> STATUS_NOK");
}

static void test_hawkbit_has_update_invalid_json(void)
{
    static const char *invalid_json = "this is not valid json {";
    char href_out[256];
    RetStatus status = hawkbit_has_update(invalid_json, href_out, sizeof(href_out));

    CHECK(status == STATUS_NOK, "invalid JSON -> STATUS_NOK");
}

static void test_hawkbit_has_update_wrong_arguments(void)
{
    static const char *json_with_update =
    "{"
        "\"_links\":{"
            "\"deploymentBase\":{"
                "\"href\":\"https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/deploymentBase/42\""
            "}"
        "}"
    "}";
    char href_out[256];
    RetStatus status = hawkbit_has_update(json_with_update, href_out, 0);

    CHECK(status == STATUS_NOK, "href_len == 0 -> STATUS_NOK");
}

/************** hawkbit_parse_deployment ****************/

static void test_hawkbit_parse_deployment_valid(void)
{
    static char *json =
    "{"
        "\"deployment\":{"
            "\"chunks\":[{"
                "\"artifacts\":[{"
                    "\"filename\":\"update.raucb\","
                    "\"hashes\":{\"sha256\":\"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85\"},"
                    "\"size\":1048576,"
                    "\"_links\":{\"download-http\":{\"href\":\"https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/softwaremodules/10/artifacts/update.raucb/download\"}}"
                "}]"
            "}]"
        "}"
    "}";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_OK, "valid deployment -> STATUS_OK");
    CHECK(strcmp(info.filename, "update.raucb") == 0, "filename correct");
    CHECK(strcmp(info.sha256, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85") == 0,
          "sha256 correct");
    CHECK(info.size == 1048576, "size correct");
    CHECK(strcmp(info.download_url,
          "https://my.hawkbit.example.com/DEFAULT/controller/v1/abcd1234/softwaremodules/10/artifacts/update.raucb/download") == 0,
          "download_url correct");
}

static void test_hawkbit_parse_deployment_missing_deployment_key(void)
{
    static char *json = "{\"notdeployment\":{}}";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_NOK, "no deployment key -> STATUS_NOK");
}

static void test_hawkbit_parse_deployment_chunks_not_array(void)
{
    static char *json = "{\"deployment\":{\"chunks\":{}}}";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_NOK, "chunks is not an array -> STATUS_NOK");
}

static void test_hawkbit_parse_deployment_artifacts_not_array(void)
{
    static char *json = "{\"deployment\":{\"chunks\":[{\"artifacts\":{}}]}}";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_NOK, "artifacts is not an array -> STATUS_NOK");
}

static void test_hawkbit_parse_deployment_empty_artifacts_array(void)
{
    static char *json = "{\"deployment\":{\"chunks\":[{\"artifacts\":[]}]}}";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_NOK, "empty artifacts array -> STATUS_NOK");
}

static void test_hawkbit_parse_deployment_invalid_json(void)
{
    static char *json = "this is not valid json";

    struct artifact_info info = {0};
    RetStatus status = hawkbit_parse_deployment(json, &info);

    CHECK(status == STATUS_NOK, "invalid JSON -> STATUS_NOK");
}

static void test_hawkbit_parse_deployment_missing_optional_fields(void)
{
    static char *json =
    "{"
        "\"deployment\":{"
            "\"chunks\":[{"
                "\"artifacts\":[{"
                    "\"filename\":\"update.raucb\""
                "}]"
            "}]"
        "}"
    "}";

    struct artifact_info info = {0};
    snprintf(info.sha256, sizeof(info.sha256), "UNSET");
    info.size = -1;

    RetStatus status = hawkbit_parse_deployment(json, &info);

    /* Actual behavior of the current code: only the presence of the
       artifact object matters. An individual missing field (here
       sha256/size) is NOT treated as an error -- it simply keeps
       whatever value it had before the call. This test documents that
       behavior, it does not claim it is ideal. */
    CHECK(status == STATUS_OK, "missing optional fields -> STATUS_OK anyway");
    CHECK(strcmp(info.filename, "update.raucb") == 0, "filename correctly set");
    CHECK(strcmp(info.sha256, "UNSET") == 0, "sha256 missing -> previous value kept");
    CHECK(info.size == -1, "size missing -> previous value kept");
}

/************** calculate_sha256 ****************/

static void write_test_file(const char *path, const char *content)
{
    FILE *f = fopen(path, "wb");
    if (f)
    {
        fwrite(content, 1, strlen(content), f);
        fclose(f);
    }
}

static void test_calculate_sha256_known_value(void)
{
    const char *path = "/tmp/ota_agent_test_sha256_input.txt";
    write_test_file(path, "abc");

    char sha256_hex[SHA256_HEX_SIZE];
    RetStatus status = calculate_sha256(path, sha256_hex);

    CHECK(status == STATUS_OK, "existing file -> STATUS_OK");
    CHECK(strcmp(sha256_hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0,
          "correct sha256 fingerprint for \"abc\"");

    remove(path);
}

static void test_calculate_sha256_missing_file(void)
{
    char sha256_hex[SHA256_HEX_SIZE];
    RetStatus status = calculate_sha256("/tmp/this_file_almost_certainly_does_not_exist.bin", sha256_hex);

    CHECK(status == STATUS_NOK, "missing file -> STATUS_NOK");
}

int main(void)
{
    test_extract_action_id_valid();
    test_extract_action_id_with_query_params();
    test_extract_action_id_malformed();
    test_extract_action_id_missing_segment();

    test_hawkbit_has_update_with_valid_href();
    test_hawkbit_has_update_without_links_object();
    test_hawkbit_has_update_links_without_deploymentBase();
    test_hawkbit_has_update_without_href();
    test_hawkbit_has_update_href_not_string();
    test_hawkbit_has_update_invalid_json();
    test_hawkbit_has_update_wrong_arguments();

    test_hawkbit_parse_deployment_valid();
    test_hawkbit_parse_deployment_missing_deployment_key();
    test_hawkbit_parse_deployment_chunks_not_array();
    test_hawkbit_parse_deployment_artifacts_not_array();
    test_hawkbit_parse_deployment_empty_artifacts_array();
    test_hawkbit_parse_deployment_invalid_json();
    test_hawkbit_parse_deployment_missing_optional_fields();

    test_calculate_sha256_known_value();
    test_calculate_sha256_missing_file();

    printf("\n%d/%d tests OK\n", tests_run - tests_failed, tests_run);

    return tests_failed == 0 ? 0 : 1;
}