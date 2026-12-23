#include <sculk/jsonc/libjsonc.hpp>

#ifdef JSONC_TEST_C_API
#include <sculk/cjsonc/libjsonc.h>
#endif

int main() {
    auto value = sculk::jsonc::ordered_jsonc::parse("{\"value\":1}", false, false, true);
#if defined(JSONC_USE_EXPECTED) || defined(JSONC_NO_EXCEPTION)
    if (!value || value->size() != 1) return 1;
#else
    if (value.size() != 1) return 1;
#endif
#ifdef JSONC_TEST_C_API
    jsonc_value_t parsed = nullptr;
    if (jsonc_parse_content(&parsed, "{\"value\":1}", false) != JSONC_STATUS_OK || parsed == nullptr) return 1;
    jsonc_free_value(parsed);
#endif
    return 0;
}
