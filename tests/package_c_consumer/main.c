#include <sculk/cjsonc/libjsonc.h>

int main(void) {
    jsonc_value_t value = NULL;
    if (jsonc_parse_content(&value, "{\"value\":1}", false) != JSONC_STATUS_OK || value == NULL) { return 1; }
    jsonc_free_value(value);
    return 0;
}
