#include <sculk/cjsonc/libjsonc.h>

int main(void) {
    jsonc_variant_t value = jsonc_parse_content("{\"value\":1}", false);
    if (value == NULL) { return 1; }
    jsonc_free_type_variant(value);
    return 0;
}
