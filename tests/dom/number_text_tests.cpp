#include "simdjson.h"
#include "test_macros.h"

#include <string>
#include <vector>

using namespace simdjson;

namespace number_text_tests {

  // Floating-point numbers in the shapes the number parser distinguishes: fraction,
  // exponent, signs, long digit runs (slow path), and values that round to 0.
  const std::vector<std::string> &floats() {
    static const std::vector<std::string> values{
      "0.0", "-0.0", "1.5", "-1.5", "3.141592653589793", "1577836800.123456789",
      "0.12345678901234567890", "1e1", "1E10", "1e-10", "-2.5e+3", "1.577836800123456789e9",
      "12345678901234567890.12345678901234567890", "1.7976931348623157e308", "4.9e-324",
      "0.1000000000000000055511151231257827021181583404541015625", "1e-400", "-0e-999",
      "100000000000000000000000000000000000000000000.5"
    };
    return values;
  }

  bool check_text(dom::element element, const std::string &expected) {
    std::string_view text;
    ASSERT_SUCCESS(element.get_number_text().get(text));
    ASSERT_EQUAL(text, expected);
    ASSERT_EQUAL(element.type(), dom::element_type::DOUBLE);
    return true;
  }

  bool option_off_by_default() {
    TEST_START();
    dom::parser parser;
    ASSERT_FALSE(parser.keep_number_text());
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"x":1.5})"_padded).get(doc));
    ASSERT_ERROR(doc["x"].get_number_text(), INCORRECT_TYPE);
    double value;
    ASSERT_SUCCESS(doc["x"].get_double().get(value));
    ASSERT_EQUAL(value, 1.5);
    TEST_SUCCEED();
  }

  bool keeps_text() {
    TEST_START();
    dom::parser plain;
    dom::parser parser;
    parser.keep_number_text(true);
    ASSERT_TRUE(parser.keep_number_text());
    for (const auto &number : floats()) {
      // Each number as the root, in an array, in an object, and between strings, whose
      // positions in the string buffer must not move.
      for (const std::string &json : {number, "[" + number + "]", "[" + number + ",1]",
          "{\"k\":" + number + "}", "[\"a\"," + number + ",\"bc\"," + number + ",\"\"]",
          " \t\n" + number + " \n"}) {
        dom::element doc, reference;
        ASSERT_SUCCESS(parser.parse(padded_string(json)).get(doc));
        ASSERT_SUCCESS(plain.parse(padded_string(json)).get(reference));
        // Keeping the text changes neither the values nor the serialization.
        ASSERT_EQUAL(to_string(doc), to_string(reference));
        if (doc.type() == dom::element_type::DOUBLE) {
          ASSERT_TRUE(check_text(doc, number));
          continue;
        }
        if (doc.is_object()) {
          dom::element value;
          ASSERT_SUCCESS(doc["k"].get(value));
          ASSERT_TRUE(check_text(value, number));
          continue;
        }
        dom::array array;
        ASSERT_SUCCESS(doc.get_array().get(array));
        for (dom::element value : array) {
          if (value.type() == dom::element_type::DOUBLE) {
            ASSERT_TRUE(check_text(value, number));
          } else {
            ASSERT_ERROR(value.get_number_text(), INCORRECT_TYPE);
          }
        }
        if (array.size() == 5) {
          std::string_view a, bc, empty;
          ASSERT_SUCCESS(array.at(0).get_string().get(a));
          ASSERT_SUCCESS(array.at(2).get_string().get(bc));
          ASSERT_SUCCESS(array.at(4).get_string().get(empty));
          ASSERT_EQUAL(a, "a");
          ASSERT_EQUAL(bc, "bc");
          ASSERT_EQUAL(empty, "");
        }
      }
    }
    TEST_SUCCEED();
  }

  bool only_doubles_have_text() {
    TEST_START();
    dom::parser parser;
    parser.keep_number_text(true);
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(
        R"([1,-1,0,-0,18446744073709551615,-9223372036854775808,123456789012345678901,"1.5",true,false,null,[],{}])"_padded)
        .get(doc));
    dom::array array;
    ASSERT_SUCCESS(doc.get_array().get(array));
    ASSERT_EQUAL(array.size(), 13);
    for (dom::element value : array) {
      ASSERT_ERROR(value.get_number_text(), INCORRECT_TYPE);
    }
    ASSERT_ERROR(simdjson_result<dom::element>(NO_SUCH_FIELD).get_number_text(), NO_SUCH_FIELD);
    TEST_SUCCEED();
  }

  bool many_numbers() {
    TEST_START();
    // Enough numbers and strings to move the offsets in the string buffer far from 0.
    std::string json = "[";
    std::vector<std::string> expected;
    for (size_t i = 0; i < 20000; ++i) {
      if (i) { json += ','; }
      std::string number = std::to_string(i) + "." + std::to_string(i * 7919 % 100000) + "e-" + std::to_string(i % 17);
      json += number;
      expected.push_back(number);
      json += ",\"" + std::string(i % 5, 'x') + "\"";
    }
    json += "]";
    dom::parser parser;
    parser.keep_number_text(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(padded_string(json)).get(doc));
    dom::array array;
    ASSERT_SUCCESS(doc.get_array().get(array));
    size_t index = 0;
    for (dom::element value : array) {
      if (value.type() == dom::element_type::STRING) { continue; }
      ASSERT_TRUE(check_text(value, expected[index++]));
    }
    ASSERT_EQUAL(index, expected.size());
    TEST_SUCCEED();
  }

  bool longest_text() {
    TEST_START();
    dom::parser parser;
    parser.keep_number_text(true);
    for (size_t length : {size_t(internal::NUMBER_TEXT_MAX_LENGTH), size_t(internal::NUMBER_TEXT_MAX_LENGTH + 1)}) {
      std::string number = "0.";
      number.append(length - number.size() - 1, '0');
      number += '1';
      ASSERT_EQUAL(number.size(), length);
      dom::array doc;
      ASSERT_SUCCESS(parser.parse(padded_string("[" + number + "]")).get_array().get(doc));
      dom::element value;
      ASSERT_SUCCESS(doc.at(0).get(value));
      ASSERT_EQUAL(value.type(), dom::element_type::DOUBLE);
      if (length <= internal::NUMBER_TEXT_MAX_LENGTH) {
        ASSERT_TRUE(check_text(value, number));
      } else {
        // Too long to be located in the payload: the double has no text.
        ASSERT_ERROR(value.get_number_text(), INCORRECT_TYPE);
      }
      double d;
      ASSERT_SUCCESS(value.get_double().get(d));
      ASSERT_EQUAL(d, 0.0);
    }
    TEST_SUCCEED();
  }

  bool parse_many() {
    TEST_START();
    // parse_many() must honor keep_number_text() on a parser that never ran parse().
    const auto input = R"([1.25,"s",-2.5e-3]
{"a":0.125,"b":1}
1577836800.123456789
"x"
6.02214076E+23
)"_padded;
    const std::vector<std::string> expected{"1.25", "-2.5e-3", "0.125", "1577836800.123456789", "6.02214076E+23"};
    for (size_t batch_size : {size_t(dom::DEFAULT_BATCH_SIZE), size_t(32)}) {
      dom::parser parser;
      parser.keep_number_text(true);
      dom::document_stream stream;
      ASSERT_SUCCESS(parser.parse_many(input, batch_size).get(stream));
      std::vector<std::string> texts;
      for (auto result : stream) {
        dom::element doc;
        ASSERT_SUCCESS(result.get(doc));
        std::vector<dom::element> values;
        dom::array array;
        dom::object object;
        if (doc.get_array().get(array) == SUCCESS) {
          for (dom::element value : array) { values.push_back(value); }
        } else if (doc.get_object().get(object) == SUCCESS) {
          for (dom::key_value_pair field : object) { values.push_back(field.value); }
        } else {
          values.push_back(doc);
        }
        for (dom::element value : values) {
          std::string_view text;
          if (value.get_number_text().get(text) == SUCCESS) { texts.emplace_back(text); }
        }
      }
      ASSERT_EQUAL(texts.size(), expected.size());
      for (size_t i = 0; i < texts.size(); ++i) { ASSERT_EQUAL(texts[i], expected[i]); }
    }
    TEST_SUCCEED();
  }

  bool unpadded() {
    TEST_START();
    dom::parser parser;
    parser.keep_number_text(true);
    std::vector<std::string> numbers = floats();
    // Digits that reach the last bytes of the buffer, at every distance from its end.
    for (size_t digits = 1; digits <= 3 * SIMDJSON_PADDING + 5; ++digits) {
      numbers.push_back("0." + std::string(digits, '9'));
    }
    for (const auto &number : numbers) {
      for (const std::string &json : {number, "[" + number + "]", "{\"k\":" + number + "}",
          "[123456789," + number + "]"}) {
        // Exact-size buffer: under AddressSanitizer, a read past the end fails the test.
        std::vector<char> exact(json.begin(), json.end());
        dom::element doc;
        ASSERT_SUCCESS(parser.parse_unpadded(exact.data(), exact.size()).get(doc));
        dom::element value = doc;
        dom::array array;
        if (doc.get_array().get(array) == SUCCESS) {
          ASSERT_SUCCESS(array.at(array.size() - 1).get(value));
        } else if (doc.is_object()) {
          ASSERT_SUCCESS(doc["k"].get(value));
        }
        ASSERT_TRUE(check_text(value, number));
      }
    }
    TEST_SUCCEED();
  }

  bool run() {
    return option_off_by_default() &&
           keeps_text() &&
           only_doubles_have_text() &&
           many_numbers() &&
           longest_text() &&
           parse_many() &&
           unpadded();
  }

} // namespace number_text_tests

int main() {
  return number_text_tests::run() ? 0 : 1;
}
