module;

#include <sculk/jsonc/libjsonc.hpp>

export module sculk.jsonc;

export namespace sculk::jsonc {
using ::sculk::jsonc::basic_ordered_json;
using ::sculk::jsonc::basic_ordered_jsonc;
using ::sculk::jsonc::basic_sorted_json;
using ::sculk::jsonc::basic_sorted_jsonc;
using ::sculk::jsonc::error_type;
using ::sculk::jsonc::json;
using ::sculk::jsonc::jsonc;
using ::sculk::jsonc::ordered_json;
using ::sculk::jsonc::ordered_jsonc;
using ::sculk::jsonc::parse_error_code;
using ::sculk::jsonc::serialization_error_code;
using ::sculk::jsonc::sorted_json;
using ::sculk::jsonc::sorted_jsonc;
using ::sculk::jsonc::value_type;

#ifndef JSONC_NO_EXCEPTION
using ::sculk::jsonc::invalid_state;
using ::sculk::jsonc::key_error;
using ::sculk::jsonc::out_of_range;
using ::sculk::jsonc::parse_error;
using ::sculk::jsonc::serialization_error;
using ::sculk::jsonc::type_error;
#endif

#ifdef JSONC_USE_EXPECTED
using ::sculk::jsonc::basic_generic_error_info;
using ::sculk::jsonc::basic_parse_error_info;
using ::sculk::jsonc::basic_parse_result;
using ::sculk::jsonc::basic_result;
using ::sculk::jsonc::basic_serialization_error_info;
using ::sculk::jsonc::basic_serialization_result;
using ::sculk::jsonc::generic_error_info;
using ::sculk::jsonc::parse_error_info;
using ::sculk::jsonc::parse_result;
using ::sculk::jsonc::result;
using ::sculk::jsonc::serialization_error_info;
using ::sculk::jsonc::serialization_result;
#endif
} // namespace sculk::jsonc

export namespace sculk::jsonc::pmr {
using ::sculk::jsonc::pmr::allocator_type;
using ::sculk::jsonc::pmr::ordered_json;
using ::sculk::jsonc::pmr::ordered_jsonc;
using ::sculk::jsonc::pmr::sorted_json;
using ::sculk::jsonc::pmr::sorted_jsonc;
} // namespace sculk::jsonc::pmr
