#ifndef SIMDJSON_INTERNAL_TAPE_TYPE_H
#define SIMDJSON_INTERNAL_TAPE_TYPE_H

#include <cstdint>

namespace simdjson {
namespace internal {

/**
 * The possible types in the tape.
 */
enum class tape_type {
  ROOT = 'r',
  START_ARRAY = '[',
  START_OBJECT = '{',
  END_ARRAY = ']',
  END_OBJECT = '}',
  STRING = '"',
  INT64 = 'l',
  UINT64 = 'u',
  DOUBLE = 'd',
  TRUE_VALUE = 't',
  FALSE_VALUE = 'f',
  NULL_VALUE = 'n',
  BIGINT = 'Z'  // Big integer stored as string in string buffer
}; // enum class tape_type

/**
 * With dom::parser::keep_number_text(true), the payload of the first tape element of a double
 * locates the text of the number in the string buffer: the offset in its upper 33 bits and the
 * length in its lower 23 bits. A payload of 0 means that the text was not kept.
 */
constexpr uint64_t NUMBER_TEXT_LENGTH_BITS = 23;
constexpr uint64_t NUMBER_TEXT_MAX_LENGTH = (uint64_t(1) << NUMBER_TEXT_LENGTH_BITS) - 1;

} // namespace internal
} // namespace simdjson

#endif // SIMDJSON_INTERNAL_TAPE_TYPE_H
