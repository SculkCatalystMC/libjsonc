#include <sculk/jsonc/libjsonc.hpp>

#if defined(JSONC_TEST_TSL) && !defined(JSONC_USE_TSL_ORDERED_MAP)
#error "The ordered-map backend definition was not propagated"
#endif
#if !defined(JSONC_TEST_TSL) && defined(JSONC_USE_TSL_ORDERED_MAP)
#error "The built-in backend unexpectedly enabled ordered-map"
#endif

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
    auto parsed = jsonc_parse_content("{\"value\":1}", false);
    if (parsed == nullptr) return 1;
    jsonc_free_type_variant(parsed);
#endif
    return 0;
}
