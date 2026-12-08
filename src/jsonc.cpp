// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#ifndef JSONC_NO_EXCEPTION
#define JSONC_NO_EXCEPTION
#endif
#ifdef JSONC_USE_EXPECTED
#undef JSONC_USE_EXPECTED
#endif
#include "sculk/jsonc/jsonc.hpp"
#include "sculk/cjsonc/jsonc.h"
#include <cstring>

#define JSONC_VERSION_MAJOR 2
#define JSONC_VERSION_MINOR 0
#define JSONC_VERSION_PATCH 0

#define JSONC_STRINGIZE_INNER(S) #S
#define JSONC_STRINGIZE(S)       JSONC_STRINGIZE_INNER(S)

inline size_t copy_string(char* data, size_t length, const std::string& str) {
    if (data != nullptr && length != 0) {
        const size_t copied = (length - 1 < str.size()) ? length - 1 : str.size();
        if (copied != 0) { std::memcpy(data, str.data(), copied); }
        data[copied] = '\0';
    }
    return str.size();
}

struct ErrorManager {
    static thread_local std::string mLastError;

    const char* getLastError() const { return mLastError.c_str(); }

    void setLastError(std::string_view error) { mLastError = error; }

    static ErrorManager& getInstance() {
        static ErrorManager instance{};
        return instance;
    }
};

thread_local std::string ErrorManager::mLastError{};

inline bool reject_null_text(const char* text, const char* error) {
    if (text != nullptr) { return false; }
    ErrorManager::getInstance().setLastError(error);
    return true;
}

struct jsonc_object_iterator_state {
    sculk::jsonc::ordered_jsonc::object_type* object;
    size_t                                    index;
};

struct jsonc_array_iterator_state {
    sculk::jsonc::ordered_jsonc::array_type* array;
    size_t                                   index;
};

extern "C" {

const char* jsonc_get_library_version_string(void) {
    return "v" JSONC_STRINGIZE(JSONC_VERSION_MAJOR) "." JSONC_STRINGIZE(JSONC_VERSION_MINOR) "." JSONC_STRINGIZE(JSONC_VERSION_PATCH);
}

uint8_t jsonc_get_library_version_major(void) { return JSONC_VERSION_MAJOR; }
uint8_t jsonc_get_library_version_minor(void) { return JSONC_VERSION_MINOR; }
uint8_t jsonc_get_library_version_patch(void) { return JSONC_VERSION_PATCH; }

const char* jsonc_get_last_error(void) { return ErrorManager::getInstance().getLastError(); }
void        jsonc_clear_last_error(void) { ErrorManager::getInstance().setLastError(""); }

jsonc_variant_t jsonc_parse_content(const char* content, bool allow_trailing_comma) {
    if (content == nullptr) {
        ErrorManager::getInstance().setLastError("content must not be NULL");
        return nullptr;
    }
    auto result = sculk::jsonc::ordered_jsonc::parse(content, allow_trailing_comma);
    if (result) {
        auto* parsed = new (std::nothrow) sculk::jsonc::ordered_jsonc(std::move(*result));
        if (parsed == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
        return parsed;
    }
    ErrorManager::getInstance().setLastError(result.error());
    return nullptr;
}

int jsonc_get_variant_type(jsonc_variant_t handle) { return static_cast<int>(static_cast<sculk::jsonc::ordered_jsonc*>(handle)->type()); }

bool        jsonc_variant_to_bool(jsonc_variant_t handle) { return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->get<bool>(); }
int64_t     jsonc_variant_to_signed(jsonc_variant_t handle) { return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->get<int64_t>(); }
uint64_t    jsonc_variant_to_unsigned(jsonc_variant_t handle) { return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->get<uint64_t>(); }
long double jsonc_variant_to_float(jsonc_variant_t handle) { return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->get<long double>(); }

const char* jsonc_variant_as_string(jsonc_variant_t handle) { return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->as<std::string>().c_str(); }
const char* jsonc_variant_as_big_int(jsonc_variant_t handle) {
    return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->as<sculk::jsonc::detail::basic_big_integer>().view_.c_str();
}
const char* jsonc_variant_as_high_precision_float(jsonc_variant_t handle) {
    return static_cast<sculk::jsonc::ordered_jsonc*>(handle)->as<sculk::jsonc::detail::basic_high_precision_float>().view_.c_str();
}

jsonc_object_t jsonc_variant_as_object(jsonc_variant_t handle) {
    return &static_cast<sculk::jsonc::ordered_jsonc*>(handle)->as<sculk::jsonc::ordered_jsonc::object_type>();
}
jsonc_array_t jsonc_variant_as_array(jsonc_variant_t handle) {
    return &static_cast<sculk::jsonc::ordered_jsonc*>(handle)->as<sculk::jsonc::ordered_jsonc::array_type>();
}

size_t jsonc_variant_get_comments_before(jsonc_variant_t handle, char* data, size_t length) {
    if (static_cast<sculk::jsonc::ordered_jsonc*>(handle)->has_before_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc*>(handle)->before_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}

size_t jsonc_variant_get_comments_after(jsonc_variant_t handle, char* data, size_t length) {
    if (static_cast<sculk::jsonc::ordered_jsonc*>(handle)->has_after_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc*>(handle)->after_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }

    return copy_string(data, length, "");
}

void jsonc_variant_merge_comments(jsonc_variant_t lhs, jsonc_variant_t rhs) {
    static_cast<sculk::jsonc::ordered_jsonc*>(lhs)->merge_comments(*static_cast<sculk::jsonc::ordered_jsonc*>(rhs));
}

void jsonc_variant_set_comments_before(jsonc_variant_t handle, const char* comments) {
    auto* value = static_cast<sculk::jsonc::ordered_jsonc*>(handle);
    if (comments == nullptr) {
        value->clear_before_comments();
    } else {
        value->before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
void jsonc_variant_set_comments_after(jsonc_variant_t handle, const char* comments) {
    auto* value = static_cast<sculk::jsonc::ordered_jsonc*>(handle);
    if (comments == nullptr) {
        value->clear_after_comments();
    } else {
        value->after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}

size_t jsonc_variant_dump(
    jsonc_variant_t handle,
    char*           data,
    size_t          length,
    int             indent,
    bool            ensure_ascii,
    bool            ignore_comments,
    bool            multi_line_comments_format
) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc*>(handle)->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format);
    return copy_string(data, length, result);
}

bool jsonc_object_contains(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->contains(key);
}

bool jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).is_number_integer();
}

bool jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).is_number_float();
}

bool jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).is_number();
}

int jsonc_object_get_type(jsonc_object_t handle, const char* key) {
    return static_cast<int>(static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).type());
}

bool jsonc_object_get_bool(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get<bool>();
}
void jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = value;
}

int64_t jsonc_object_get_signed(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get<int64_t>();
}
void jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = value;
}

uint64_t jsonc_object_get_unsigned(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get<uint64_t>();
}
void jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = value;
}

size_t jsonc_object_get_any_int(jsonc_object_t handle, char* data, size_t length, const char* key) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get_any_int_view();
    return copy_string(data, length, result);
}
bool jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}

long double jsonc_object_get_float(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get<long double>();
}
void jsonc_object_set_float(jsonc_object_t handle, const char* key, long double value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = value;
}

size_t jsonc_object_get_any_float(jsonc_object_t handle, char* data, size_t length, const char* key) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get_any_float_view();
    return copy_string(data, length, result);
}
bool jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}

size_t jsonc_object_get_any_number(jsonc_object_t handle, char* data, size_t length, const char* key) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).get_any_number_view();
    return copy_string(data, length, result);
}
bool jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid number");
    }
    return val.has_value();
}

const char* jsonc_object_get_string(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).as<std::string>().c_str();
}
void jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return; }
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = std::string_view(value);
}

jsonc_object_t jsonc_object_get_object(jsonc_object_t handle, const char* key) {
    return &static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).as<sculk::jsonc::ordered_jsonc::object_type>();
}
jsonc_object_t jsonc_object_add_new_object(jsonc_object_t handle, const char* key) {
    auto& res = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = sculk::jsonc::ordered_jsonc::object_type();
    return &res.as<sculk::jsonc::ordered_jsonc::object_type>();
}
void jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = *static_cast<sculk::jsonc::ordered_jsonc::object_type*>(value);
}

jsonc_array_t jsonc_object_get_array(jsonc_object_t handle, const char* key) {
    return &static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).as<sculk::jsonc::ordered_jsonc::array_type>();
}
jsonc_array_t jsonc_object_add_new_array(jsonc_object_t handle, const char* key) {
    auto& res = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = sculk::jsonc::ordered_jsonc::array_type();
    return &res.as<sculk::jsonc::ordered_jsonc::array_type>();
}
void jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key) = *static_cast<sculk::jsonc::ordered_jsonc::array_type*>(value);
}

size_t jsonc_object_get_size(jsonc_object_t handle) { return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->size(); }

const char* jsonc_object_get_key_at_index(jsonc_object_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->key_index(index).c_str();
}

jsonc_object_iterator_t jsonc_object_iterator_begin(jsonc_object_t handle) {
    if (handle == nullptr) {
        ErrorManager::getInstance().setLastError("object handle must not be NULL");
        return nullptr;
    }
    auto* iterator = new (std::nothrow) jsonc_object_iterator_state{static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle), 0};
    if (iterator == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return iterator;
}

jsonc_object_iterator_t jsonc_object_iterator_end(jsonc_object_t handle) {
    if (handle == nullptr) {
        ErrorManager::getInstance().setLastError("object handle must not be NULL");
        return nullptr;
    }
    auto* object   = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle);
    auto* iterator = new (std::nothrow) jsonc_object_iterator_state{object, object->size()};
    if (iterator == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return iterator;
}

bool jsonc_object_iterator_valid(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = static_cast<jsonc_object_iterator_state*>(iterator);
    return state->object != nullptr && state->index < state->object->size();
}

void jsonc_object_iterator_next(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) { return; }
    auto* state = static_cast<jsonc_object_iterator_state*>(iterator);
    if (state->index < state->object->size()) { ++state->index; }
}

const char* jsonc_object_iterator_key(jsonc_object_iterator_t iterator) {
    if (!jsonc_object_iterator_valid(iterator)) { return nullptr; }
    auto* state = static_cast<jsonc_object_iterator_state*>(iterator);
    return state->object->key_index(state->index).c_str();
}

jsonc_variant_t jsonc_object_iterator_value(jsonc_object_iterator_t iterator) {
    if (!jsonc_object_iterator_valid(iterator)) { return nullptr; }
    auto* state = static_cast<jsonc_object_iterator_state*>(iterator);
    return &state->object->operator[](state->object->key_index(state->index));
}

void jsonc_object_iterator_free(jsonc_object_iterator_t iterator) { delete static_cast<jsonc_object_iterator_state*>(iterator); }

void jsonc_object_clear(jsonc_object_t handle) { static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->clear(); }

bool jsonc_object_remove(jsonc_object_t handle, const char* key) {
    return static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->erase(key);
}

size_t jsonc_object_dump(
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    int            indent,
    bool           ensure_ascii,
    bool           ignore_comments,
    bool           multi_line_comments_format
) {
    auto result =
        static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format);
    return copy_string(data, length, result);
}

size_t jsonc_object_get_key_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key) {
    if (static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->has_key_before_comments(key)) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->key_before_comments(key)) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}
size_t jsonc_object_get_key_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key) {
    if (static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->has_key_after_comments(key)) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->key_after_comments(key)) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}
size_t jsonc_object_get_value_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key) {
    if (static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).has_before_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).before_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}
size_t jsonc_object_get_value_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key) {
    if (static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).has_after_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key).after_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}

void jsonc_object_set_key_comments_before(jsonc_object_t handle, const char* key, const char* comments) {
    auto* object = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle);
    if (comments == nullptr) {
        object->clear_key_before_comments(key);
    } else {
        object->key_before_comments(key) = sculk::jsonc::detail::split_comments(comments);
    }
}
void jsonc_object_set_key_comments_after(jsonc_object_t handle, const char* key, const char* comments) {
    auto* object = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle);
    if (comments == nullptr) {
        object->clear_key_after_comments(key);
    } else {
        object->key_after_comments(key) = sculk::jsonc::detail::split_comments(comments);
    }
}
void jsonc_object_set_value_comments_before(jsonc_object_t handle, const char* key, const char* comments) {
    auto& value = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key);
    if (comments == nullptr) {
        value.clear_before_comments();
    } else {
        value.before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
void jsonc_object_set_value_comments_after(jsonc_object_t handle, const char* key, const char* comments) {
    auto& value = static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle)->operator[](key);
    if (comments == nullptr) {
        value.clear_after_comments();
    } else {
        value.after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}

bool jsonc_object_equals(jsonc_object_t lhs, jsonc_object_t rhs) {
    return (*static_cast<sculk::jsonc::ordered_jsonc::object_type*>(lhs)) == (*static_cast<sculk::jsonc::ordered_jsonc::object_type*>(rhs));
}

int jsonc_array_get_type(jsonc_array_t handle, size_t index) {
    return static_cast<int>(static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).type());
}

bool jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).is_number_integer();
}

bool jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).is_number_float();
}

bool jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).is_number();
}

bool jsonc_array_get_bool(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get<bool>();
}
void jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = value;
}
void jsonc_array_add_bool(jsonc_array_t handle, bool value) { static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(value); }

int64_t jsonc_array_get_signed(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get<int64_t>();
}
void jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = value;
}
void jsonc_array_add_signed(jsonc_array_t handle, int64_t value) { static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(value); }

uint64_t jsonc_array_get_unsigned(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get<uint64_t>();
}
void jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = value;
}
void jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(value);
}

size_t jsonc_array_get_any_int(jsonc_array_t handle, char* data, size_t length, size_t index) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get_any_int_view();
    return copy_string(data, length, result);
}
bool jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}
bool jsonc_array_add_any_int(jsonc_array_t handle, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(*val);
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}

long double jsonc_array_get_float(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get<long double>();
}
void jsonc_array_set_float(jsonc_array_t handle, size_t index, long double value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = value;
}
void jsonc_array_add_float(jsonc_array_t handle, long double value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(value);
}

size_t jsonc_array_get_any_float(jsonc_array_t handle, char* data, size_t length, size_t index) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get_any_float_view();
    return copy_string(data, length, result);
}
bool jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}
bool jsonc_array_add_any_float(jsonc_array_t handle, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(*val);
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}

size_t jsonc_array_get_any_number(jsonc_array_t handle, char* data, size_t length, size_t index) {
    auto result = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).get_any_number_view();
    return copy_string(data, length, result);
}
bool jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = *val;
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid number");
    }
    return val.has_value();
}
bool jsonc_array_add_any_number(jsonc_array_t handle, const char* value) {
    if (value == nullptr) {
        ErrorManager::getInstance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(*val);
    } else {
        ErrorManager::getInstance().setLastError("value is not a valid number");
    }
    return val.has_value();
}

const char* jsonc_array_get_string(jsonc_array_t handle, size_t index) {
    return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).as<std::string>().c_str();
}
void jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return; }
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = std::string_view(value);
}
void jsonc_array_add_string(jsonc_array_t handle, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return; }
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->push_back(std::string_view(value));
}

jsonc_object_t jsonc_array_get_object(jsonc_array_t handle, size_t index) {
    return &static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).as<sculk::jsonc::ordered_jsonc::object_type>();
}
jsonc_object_t jsonc_array_add_new_object(jsonc_array_t handle) {
    auto& arr = *static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle);
    arr.push_back(sculk::jsonc::ordered_jsonc::object_type());
    return &arr.back().as<sculk::jsonc::ordered_jsonc::object_type>();
}
void jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = *static_cast<sculk::jsonc::ordered_jsonc::object_type*>(value);
}

jsonc_array_t jsonc_array_get_array(jsonc_array_t handle, size_t index) {
    return &static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).as<sculk::jsonc::ordered_jsonc::array_type>();
}
jsonc_array_t jsonc_array_add_new_array(jsonc_array_t handle) {
    auto& arr = *static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle);
    arr.push_back(sculk::jsonc::ordered_jsonc::array_type());
    return &arr.back().as<sculk::jsonc::ordered_jsonc::array_type>();
}
void jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value) {
    static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index) = *static_cast<sculk::jsonc::ordered_jsonc::array_type*>(value);
}

size_t jsonc_array_get_size(jsonc_array_t handle) { return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->size(); }

jsonc_array_iterator_t jsonc_array_iterator_begin(jsonc_array_t handle) {
    if (handle == nullptr) {
        ErrorManager::getInstance().setLastError("array handle must not be NULL");
        return nullptr;
    }
    auto* iterator = new (std::nothrow) jsonc_array_iterator_state{static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle), 0};
    if (iterator == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return iterator;
}

jsonc_array_iterator_t jsonc_array_iterator_end(jsonc_array_t handle) {
    if (handle == nullptr) {
        ErrorManager::getInstance().setLastError("array handle must not be NULL");
        return nullptr;
    }
    auto* array    = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle);
    auto* iterator = new (std::nothrow) jsonc_array_iterator_state{array, array->size()};
    if (iterator == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return iterator;
}

bool jsonc_array_iterator_valid(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = static_cast<jsonc_array_iterator_state*>(iterator);
    return state->array != nullptr && state->index < state->array->size();
}

void jsonc_array_iterator_next(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) { return; }
    auto* state = static_cast<jsonc_array_iterator_state*>(iterator);
    if (state->index < state->array->size()) { ++state->index; }
}

jsonc_variant_t jsonc_array_iterator_value(jsonc_array_iterator_t iterator) {
    if (!jsonc_array_iterator_valid(iterator)) { return nullptr; }
    auto* state = static_cast<jsonc_array_iterator_state*>(iterator);
    return &state->array->operator[](state->index);
}

void jsonc_array_iterator_free(jsonc_array_iterator_t iterator) { delete static_cast<jsonc_array_iterator_state*>(iterator); }

void jsonc_array_clear(jsonc_array_t handle) { return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->clear(); }

bool jsonc_array_remove(jsonc_array_t handle, size_t index) { return static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->erase(index); }

size_t jsonc_array_dump(
    jsonc_array_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format
) {
    auto result =
        static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format);
    return copy_string(data, length, result);
}

size_t jsonc_array_get_comments_before(jsonc_array_t handle, char* data, size_t length, size_t index) {
    if (static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).has_before_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).before_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}
size_t jsonc_array_get_comments_after(jsonc_array_t handle, char* data, size_t length, size_t index) {
    if (static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).has_after_comments()) {
        std::string result{};
        for (auto& comment : static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index).after_comments()) {
            result.append(comment);
            result.push_back('\n');
        }
        result.pop_back();
        return copy_string(data, length, result);
    }
    return copy_string(data, length, "");
}

void jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments) {
    auto& value = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index);
    if (comments == nullptr) {
        value.clear_before_comments();
    } else {
        value.before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
void jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments) {
    auto& value = static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle)->operator[](index);
    if (comments == nullptr) {
        value.clear_after_comments();
    } else {
        value.after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}

bool jsonc_array_equals(jsonc_array_t lhs, jsonc_array_t rhs) {
    return (*static_cast<sculk::jsonc::ordered_jsonc::array_type*>(lhs)) == (*static_cast<sculk::jsonc::ordered_jsonc::array_type*>(rhs));
}

jsonc_object_t jsonc_create_object(void) {
    auto* object = new (std::nothrow) sculk::jsonc::ordered_jsonc::object_type();
    if (object == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return object;
}
jsonc_array_t jsonc_create_array(void) {
    auto* array = new (std::nothrow) sculk::jsonc::ordered_jsonc::array_type();
    if (array == nullptr) { ErrorManager::getInstance().setLastError("out of memory"); }
    return array;
}

void jsonc_free_object(jsonc_object_t handle) { delete static_cast<sculk::jsonc::ordered_jsonc::object_type*>(handle); }
void jsonc_free_array(jsonc_array_t handle) { delete static_cast<sculk::jsonc::ordered_jsonc::array_type*>(handle); }
void jsonc_free_type_variant(jsonc_variant_t handle) { delete static_cast<sculk::jsonc::ordered_jsonc*>(handle); }
}
