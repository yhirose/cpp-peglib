#include <gtest/gtest.h>
#include <peglib.h>

using namespace peg;

TEST(PEGTest, PEG_Grammar) {
  EXPECT_TRUE(ParserGenerator::parse_test(
      "Grammar",
      " Definition <- a / ( b c ) / d \n rule2 <- [a-zA-Z][a-z0-9-]+ "));
}

TEST(PEGTest, PEG_Definition) {
  EXPECT_TRUE(ParserGenerator::parse_test("Definition",
                                          "Definition <- a / (b c) / d "));
  EXPECT_TRUE(
      ParserGenerator::parse_test("Definition", "Definition <- a / b c / d "));
  EXPECT_TRUE(ParserGenerator::parse_test("Definition", u8"Definitiond ← a "));
  EXPECT_FALSE(ParserGenerator::parse_test("Definition", "Definition "));
  EXPECT_FALSE(ParserGenerator::parse_test("Definition", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Definition", ""));
  EXPECT_FALSE(
      ParserGenerator::parse_test("Definition", "Definition = a / (b c) / d "));
  EXPECT_TRUE(ParserGenerator::parse_test("Definition", "Macro(param) <- a "));
  EXPECT_FALSE(
      ParserGenerator::parse_test("Definition", "Macro (param) <- a "));
}

TEST(PEGTest, PEG_Expression) {
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a / (b c) / d "));
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a / b c / d "));
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a b "));
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Expression", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Expression", " a b "));

  // NOTE: The followings are actually allowed in the original Ford's paper...
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a//b "));
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a // b "));
  EXPECT_TRUE(ParserGenerator::parse_test("Expression", "a / / b "));
}

TEST(PEGTest, PEG_Sequence) {
  EXPECT_TRUE(ParserGenerator::parse_test("Sequence", "a b c d "));
  EXPECT_TRUE(ParserGenerator::parse_test("Sequence", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Sequence", "!"));
  EXPECT_FALSE(ParserGenerator::parse_test("Sequence", "<-"));
  EXPECT_FALSE(ParserGenerator::parse_test("Sequence", " a"));
}

TEST(PEGTest, PEG_Prefix) {
  EXPECT_TRUE(ParserGenerator::parse_test("Prefix", "&[a]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Prefix", "![']"));
  EXPECT_FALSE(ParserGenerator::parse_test("Prefix", "-[']"));
  EXPECT_FALSE(ParserGenerator::parse_test("Prefix", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Prefix", " a"));
}

TEST(PEGTest, PEG_Suffix) {
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa? "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa* "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa+ "));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", "aaa{} "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa{10} "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa{10,} "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa{10,100} "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", "aaa{,100} "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", ". + "));
  EXPECT_TRUE(ParserGenerator::parse_test("Suffix", ". {10} "));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", "?"));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", "+"));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", "{10}"));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Suffix", " a"));
}

TEST(PEGTest, PEG_Primary) {
  EXPECT_TRUE(ParserGenerator::parse_test("Primary", "_Identifier0_ "));
  EXPECT_FALSE(ParserGenerator::parse_test("Primary", "_Identifier0_<-"));
  EXPECT_TRUE(ParserGenerator::parse_test("Primary",
                                          "( _Identifier0_ _Identifier1_ )"));
  EXPECT_TRUE(ParserGenerator::parse_test("Primary", "'Literal String'"));
  EXPECT_TRUE(ParserGenerator::parse_test("Primary", "\"Literal String\""));
  EXPECT_TRUE(ParserGenerator::parse_test("Primary", "[a-zA-Z]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Primary", "."));
  EXPECT_FALSE(ParserGenerator::parse_test("Primary", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Primary", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Primary", " a"));
  EXPECT_FALSE(ParserGenerator::parse_test("Primary", ""));
}

TEST(PEGTest, PEG_Identifier) {
  EXPECT_TRUE(ParserGenerator::parse_test("Identifier", "_Identifier0_ "));
  EXPECT_FALSE(ParserGenerator::parse_test("Identifier", "0Identifier_ "));
  EXPECT_FALSE(ParserGenerator::parse_test("Identifier", "Iden|t "));
  EXPECT_FALSE(ParserGenerator::parse_test("Identifier", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Identifier", " a"));
  EXPECT_FALSE(ParserGenerator::parse_test("Identifier", ""));
}

TEST(PEGTest, PEG_IdentStart) {
  EXPECT_TRUE(ParserGenerator::parse_test("IdentStart", "_"));
  EXPECT_TRUE(ParserGenerator::parse_test("IdentStart", "a"));
  EXPECT_TRUE(ParserGenerator::parse_test("IdentStart", "Z"));
  EXPECT_FALSE(ParserGenerator::parse_test("IdentStart", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("IdentStart", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("IdentStart", "0"));
}

TEST(PEGTest, PEG_IdentRest) {
  EXPECT_TRUE(ParserGenerator::parse_test("IdentRest", "_"));
  EXPECT_TRUE(ParserGenerator::parse_test("IdentRest", "a"));
  EXPECT_TRUE(ParserGenerator::parse_test("IdentRest", "Z"));
  EXPECT_FALSE(ParserGenerator::parse_test("IdentRest", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("IdentRest", " "));
  EXPECT_TRUE(ParserGenerator::parse_test("IdentRest", "0"));
}

TEST(PEGTest, PEG_Literal) {
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'abc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\nb\\tc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\277\tc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\77\tc' "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "'a\\80\tc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\277\\tc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\77\\tc' "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "'a\\80\\tc' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'\n' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'\\n' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "'a\\'b' "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "'a'b' "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "'a\"'b' "));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", "\"'\\\"abc\\\"'\" "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "\"'\"abc\"'\" "));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "abc"));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", "\\"));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", u8"'日本語'"));
  EXPECT_TRUE(ParserGenerator::parse_test("Literal", u8"\"日本語\""));
  EXPECT_FALSE(ParserGenerator::parse_test("Literal", u8"日本語"));
}

TEST(PEGTest, PEG_Class) {
  EXPECT_FALSE(ParserGenerator::parse_test(
      "Class", "[]")); // NOTE: This is different from the Brian Ford's paper,
                       // but same as RegExp
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-z]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[az]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-zA-Z-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-zA-Z-0-9]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[-a]"));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", "["));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", "[a"));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", "]"));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", "a]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", u8"[あ-ん]"));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", u8"あ-ん"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[-+]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[+-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[\\^]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[\\-]"));
}

TEST(PEGTest, PEG_Negated_Class) {
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", "[^]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^a]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^a-z]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^az]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^a-zA-Z-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^a-zA-Z-0-9]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^a-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^-a]"));
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", "[^"));
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", "[^a"));
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", "^]"));
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", "^a]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", u8"[^あ-ん]"));
  EXPECT_FALSE(ParserGenerator::parse_test("NegatedClass", u8"^あ-ん"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^-+]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^+-]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^^]"));
}

TEST(PEGTest, PEG_Class_Escape) {
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[\\d]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[\\w\\s]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[\\D\\S\\W]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-z\\d_]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^\\d]"));
  EXPECT_FALSE(ParserGenerator::parse_test("Class", "[\\q]"));
}

TEST(PEGTest, PEG_Posix_Class) {
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[[:alpha:]]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[[:^digit:]]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[[:alpha:][:digit:]]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[a-z[:digit:]_]"));
  EXPECT_TRUE(ParserGenerator::parse_test("NegatedClass", "[^[:space:]]"));
  // Not a POSIX class; falls back to the literal chars '[' and ':'
  EXPECT_TRUE(ParserGenerator::parse_test("Class", "[[:]"));
}

TEST(PredefinedClassTest, Class_escape_match) {
  parser pg(R"(S <- [\d]+ '-' [\w]+ '-' [^\s]+)");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("123-abc_09-x!y"));
  EXPECT_FALSE(pg.parse("12a-abc-x"));
  EXPECT_FALSE(pg.parse("123-a c-x"));
  EXPECT_FALSE(pg.parse("123-abc-x y"));
}

TEST(PredefinedClassTest, Negated_class_escape_match) {
  parser pg(R"(S <- [\D]+)");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("abc!"));
  EXPECT_TRUE(pg.parse(u8"あいう"));
  EXPECT_FALSE(pg.parse("a1b"));
}

TEST(PredefinedClassTest, Posix_class_match) {
  parser pg(R"(S <- [[:alpha:]]+ [[:digit:]]+ [[:^space:]])");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("abc123!"));
  EXPECT_FALSE(pg.parse("abc123 "));
  EXPECT_FALSE(pg.parse("123abc!"));
}

TEST(PredefinedClassTest, Posix_class_case_insensitive) {
  parser pg(R"(S <- [[:upper:]]i+)");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("AbC"));
  EXPECT_FALSE(pg.parse("ab1"));
}

TEST(PredefinedClassTest, Negated_posix_class_case_insensitive) {
  // Case is ignored before the class is negated, which leaves no letter.
  for (auto cls :
       {"[[:^lower:]]i", "[[:^upper:]]i", "[^[:lower:]]i", "[^[:upper:]]i"}) {
    parser pg(std::string("S <- ") + cls + "+");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("1_!")) << cls;
    EXPECT_FALSE(pg.parse("a")) << cls;
    EXPECT_FALSE(pg.parse("A")) << cls;
  }
  for (auto cls : {"[^[:^lower:]]i", "[^[:^upper:]]i"}) {
    parser pg(std::string("S <- ") + cls + "+");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("aA")) << cls;
    EXPECT_FALSE(pg.parse("1")) << cls;
  }

  // Without `i`, and for the other classes, a name is what it says.
  parser as_written(R"(S <- [[:^lower:]] [^[:lower:]])");
  ASSERT_TRUE(!!as_written);
  EXPECT_TRUE(as_written.parse("AZ"));
  EXPECT_FALSE(as_written.parse("aZ"));
  EXPECT_FALSE(as_written.parse("Az"));

  parser xdigit(R"(S <- [[:xdigit:]]i+)");
  ASSERT_TRUE(!!xdigit);
  EXPECT_TRUE(xdigit.parse("fF9"));
  EXPECT_FALSE(xdigit.parse("g"));
}

TEST(PredefinedClassTest, Unknown_posix_class_is_error) {
  parser pg(R"(S <- [[:foo:]])");
  EXPECT_FALSE(!!pg);
}

TEST(PredefinedClassTest, Ascii_only_semantics) {
  parser pg(R"(S <- [\w]+)");
  ASSERT_TRUE(!!pg);
  EXPECT_FALSE(pg.parse(u8"あ")); // \w is ASCII-only
}

TEST(PEGTest, PEG_Range) {
  EXPECT_TRUE(ParserGenerator::parse_test("Range", "a"));
  EXPECT_TRUE(ParserGenerator::parse_test("Range", "a-z"));
  EXPECT_FALSE(ParserGenerator::parse_test("Range", "az"));
  EXPECT_FALSE(ParserGenerator::parse_test("Range", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Range", "a-"));
  EXPECT_FALSE(ParserGenerator::parse_test("Range", "-a"));
}

TEST(PEGTest, PEG_Char) {
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\f"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\n"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\r"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\t"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\v"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\'"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\\""));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\["));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\]"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\\\"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\000"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\377"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\477"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\087"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\079"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\00"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\77"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\80"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\08"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\0"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\7"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\8"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\x0"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\x00"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\x000"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\xa"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\xab"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\xabc"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\xA"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\xAb"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\xAbc"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\xg"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\xga"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\u0"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\u00"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\u0000"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\u000000"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\u0000000"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\uFFFF"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\u10000"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "\\u10FFFF"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\u110000"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\uFFFFFF"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "a"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "."));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", "0"));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "\\"));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", "  "));
  EXPECT_FALSE(ParserGenerator::parse_test("Char", ""));
  EXPECT_TRUE(ParserGenerator::parse_test("Char", u8"あ"));
}

TEST(PEGTest, PEG_Operators) {
  EXPECT_TRUE(ParserGenerator::parse_test("LEFTARROW", "<-"));
  EXPECT_TRUE(ParserGenerator::parse_test("SLASH", "/ "));
  EXPECT_TRUE(ParserGenerator::parse_test("AND", "& "));
  EXPECT_TRUE(ParserGenerator::parse_test("NOT", "! "));
  EXPECT_TRUE(ParserGenerator::parse_test("QUESTION", "? "));
  EXPECT_TRUE(ParserGenerator::parse_test("STAR", "* "));
  EXPECT_TRUE(ParserGenerator::parse_test("PLUS", "+ "));
  EXPECT_TRUE(ParserGenerator::parse_test("OPEN", "( "));
  EXPECT_TRUE(ParserGenerator::parse_test("CLOSE", ") "));
  EXPECT_TRUE(ParserGenerator::parse_test("DOT", ". "));
}

TEST(PEGTest, PEG_Comment) {
  EXPECT_TRUE(ParserGenerator::parse_test("Comment", "# Comment.\n"));
  EXPECT_TRUE(ParserGenerator::parse_test("Comment", "# Comment."));
  EXPECT_FALSE(ParserGenerator::parse_test("Comment", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("Comment", "a"));
}

TEST(PEGTest, PEG_Space) {
  EXPECT_TRUE(ParserGenerator::parse_test("Space", " "));
  EXPECT_TRUE(ParserGenerator::parse_test("Space", "\t"));
  EXPECT_TRUE(ParserGenerator::parse_test("Space", "\n"));
  EXPECT_FALSE(ParserGenerator::parse_test("Space", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("Space", "a"));
}

TEST(PEGTest, PEG_EndOfLine) {
  EXPECT_TRUE(ParserGenerator::parse_test("EndOfLine", "\r\n"));
  EXPECT_TRUE(ParserGenerator::parse_test("EndOfLine", "\n"));
  EXPECT_TRUE(ParserGenerator::parse_test("EndOfLine", "\r"));
  EXPECT_FALSE(ParserGenerator::parse_test("EndOfLine", " "));
  EXPECT_FALSE(ParserGenerator::parse_test("EndOfLine", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("EndOfLine", "a"));
}

TEST(PEGTest, PEG_EndOfFile) {
  EXPECT_TRUE(ParserGenerator::parse_test("EndOfFile", ""));
  EXPECT_FALSE(ParserGenerator::parse_test("EndOfFile", " "));
}

// First-Set filtering is applied to the bootstrap meta-grammar itself, so the
// meta-parser must still accept and correctly compile the full range of grammar
// syntax. Exercise the trickier constructs and confirm each grammar both loads
// and parses as expected.
TEST(PEGTest, MetaGrammarFirstSetCoverage) {
  // And-predicate, token boundary, ignore-case literal, bounded repetition
  {
    parser pg(R"(
      S <- &'h' < [a-z]+ > '_' 'END'i 'q'{2,3}
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("hello_ENDqq"));
    EXPECT_TRUE(pg.parse("hello_endqqq"));
    EXPECT_FALSE(pg.parse("xello_ENDqq")); // &'h' fails
    EXPECT_FALSE(pg.parse("hello_ENDq"));  // 'q'{2,3} needs >= 2
  }
  // Macro definition and invocation
  {
    parser pg(R"(
      S          <- Pair('x', 'y')
      Pair(A, B) <- A B
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("xy"));
    EXPECT_FALSE(pg.parse("xx"));
  }
  // Capture scope and back reference
  {
    parser pg(R"(
      S <- $q< ['"'] > [a-z]+ $q
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("'abc'"));
    EXPECT_FALSE(pg.parse("'abc\"")); // close quote must match the open one
  }
  // Precedence-climbing and ast_name instructions
  {
    parser pg(R"(
      E  <- A (OP A)* { precedence L + - }
      A  <- < [0-9]+ > { ast_name: NUMBER }
      OP <- < '+' / '-' >
      %whitespace <- [ ]*
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("1 + 2 - 3"));
  }
  // Dictionary operator
  {
    parser pg(R"(
      S <- 'cat' | 'dog' | 'cow'
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("dog"));
    EXPECT_FALSE(pg.parse("fish"));
  }
  // Cut, negated class, ignored rule, any character
  {
    parser pg(R"(
      S     <- 'a' ↑ [^0-9] Drop .
      ~Drop <- '_'
    )");
    ASSERT_TRUE(!!pg);
    EXPECT_TRUE(pg.parse("ab_Z"));
    EXPECT_FALSE(pg.parse("a1_Z")); // [^0-9] fails on a digit
  }
}

// =============================================================================
// Escape Tests
// =============================================================================

TEST(EscapeTest, Class_escaped_dash_is_literal) {
  // \- inside a character class is a literal dash, not a range operator.
  parser pg(R"(S <- [\-]+)");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("-"));
  EXPECT_TRUE(pg.parse("--"));
  EXPECT_FALSE(pg.parse("a"));
}

TEST(EscapeTest, Class_escaped_caret_is_literal) {
  // \^ inside a character class is a literal caret.
  parser pg(R"(S <- [\^]+)");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("^"));
  EXPECT_TRUE(pg.parse("^^"));
  EXPECT_FALSE(pg.parse("a"));
}

TEST(EscapeTest, Class_escaped_dash_in_set) {
  // [a\-z] is the set {a, -, z}, not the range a-z (dash is escaped/literal).
  parser pg(R"(S <- [a\-z]+)");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("a"));
  EXPECT_TRUE(pg.parse("z"));
  EXPECT_TRUE(pg.parse("-"));
  EXPECT_TRUE(pg.parse("a-z"));
  EXPECT_FALSE(pg.parse("b"));
}

TEST(EscapeTest, Literal_escaped_dash_and_caret) {
  // \- and \^ are literal - and ^ in string literals.
  parser pg(R"(S <- '\-' '\^')");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("-^"));
  EXPECT_FALSE(pg.parse("-"));
  EXPECT_FALSE(pg.parse("^"));
}

TEST(EscapeTest, Class_form_feed_and_vtab) {
  // \f (form feed) and \v (vertical tab) escapes match the control characters.
  parser pg(R"(S <- [\f\v]+)");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("\f"));
  EXPECT_TRUE(pg.parse("\v"));
  EXPECT_TRUE(pg.parse("\f\v"));
  EXPECT_FALSE(pg.parse("f"));
  EXPECT_FALSE(pg.parse("v"));
}

TEST(EscapeTest, Literal_form_feed) {
  // \f in a string literal matches U+000C.
  parser pg(R"(S <- 'a\fb')");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("a\fb"));
  EXPECT_FALSE(pg.parse("afb"));
}

TEST(EscapeTest, Literal_numeric_escape_takes_only_its_digits) {
  // An escape takes as many digits as the Char rule allows; a digit after it
  // is a character of its own.
  struct Case {
    const char *grammar;
    const char *input;
  };
  for (const auto &[grammar, input] : {
           Case{R"(S <- '\x41B')", "AB"},
           Case{R"(S <- '\x412')", "A2"},
           Case{R"(S <- '\1014')", "A4"},
           Case{R"(S <- '\477')", "'7"},
           Case{R"(S <- '\78')", "\a8"},
           Case{R"(S <- '\u00004142')", "A42"},
           Case{R"(S <- '\u10FFFF0')", "\xF4\x8F\xBF\xBF"
                                       "0"},
           Case{R"(S <- '\u123456')", "\xF0\x92\x8D\x85"
                                      "6"},
           Case{R"(S <- '\u0041B')", "\xD0\x9B"},
       }) {
    parser pg(grammar);
    ASSERT_TRUE(!!pg) << grammar;
    EXPECT_TRUE(pg.parse(input)) << grammar;
  }
}

TEST(GrammarRejectionTest, Reject_out_of_order_class_range) {
  parser pg;
  std::string message;
  pg.set_logger([&](size_t, size_t, const std::string &msg) { message = msg; });
  EXPECT_FALSE(pg.load_grammar("S <- [b-a]"));
  EXPECT_EQ("character range is out of order...", message);
}

TEST(GrammarRejectionTest, Reject_surrogate_escape) {
  for (const auto *grammar : {
           R"(S <- [\uD800])",
           R"(S <- [^\u0DFFF])",
           R"(S <- [a-\u00D800])",
           R"(S <- 'a\uD800-b')",
           R"(S <- "\uD800"i)",
           R"(S <- 'a' | '\uD800')",
           R"(S <- 'a' { error_message "\uD800" })",
       }) {
    parser pg;
    std::string message;
    pg.set_logger(
        [&](size_t, size_t, const std::string &msg) { message = msg; });
    EXPECT_FALSE(pg.load_grammar(grammar)) << grammar;
    EXPECT_EQ("a \\u escape names a surrogate...", message) << grammar;
  }

  // The code points on both sides of the surrogates
  parser pg(R"(S <- [\uD7FF] '\uE000')");
  EXPECT_TRUE(pg.parse("\xED\x9F\xBF\xEE\x80\x80"));
}

TEST(GrammarRejectionTest, Columns_of_load_errors_are_in_code_points) {
  const auto too_large =
      std::to_string(std::numeric_limits<size_t>::max()) + "0";
  const std::vector<std::pair<std::string, size_t>> cases = {
      {"[b-a]", 11},
      {"[[:nope:]]", 11},
      {"'a'{" + too_large + "}", 14},
      {R"([\uD800])", 11}};
  for (const auto &[rest, expected_col] : cases) {
    size_t line = 0;
    size_t col = 0;
    auto column = [&](const std::string &grammar) {
      parser pg;
      pg.set_logger([&](size_t ln, size_t c, const std::string &) {
        line = ln;
        col = c;
      });
      EXPECT_FALSE(pg.load_grammar(grammar)) << grammar;
      return col;
    };

    EXPECT_EQ(expected_col, column("S <- 'a' " + rest)) << rest;
    EXPECT_EQ(expected_col, column("S <- '\xE3\x81\x82' " + rest)) << rest;
    EXPECT_EQ(expected_col, column("S <- '\xF0\x9F\x98\x80' " + rest)) << rest;
    EXPECT_EQ(1, line) << rest;
  }
}

TEST(GrammarRejectionTest, Reject_deeply_nested_grammar) {
  auto nested = [](size_t depth, const std::string &open) {
    std::string grammar = "S <- ";
    for (size_t i = 0; i < depth; i++) {
      grammar += open;
    }
    return grammar + "'a'" + std::string(depth, ')') + "\nM(x) <- x";
  };

  for (const auto &open : {"(", "M("}) {
    parser pg;
    std::string message;
    pg.set_logger(
        [&](size_t, size_t, const std::string &msg) { message = msg; });
    EXPECT_FALSE(pg.load_grammar(nested(20000, open))) << open;
    EXPECT_EQ("exceeded the maximum nesting depth of 400", message) << open;

    ASSERT_TRUE(pg.load_grammar(nested(50, open))) << open;
    EXPECT_TRUE(pg.parse("a")) << open;
  }
}

TEST(GrammarRejectionTest, Reject_out_of_range_repetition_count) {
  const auto largest = std::to_string(std::numeric_limits<size_t>::max());
  const auto too_large = largest + "0";
  const std::vector<std::pair<std::string, size_t>> cases = {
      {too_large, 10},        {too_large + ",", 10},  {"," + too_large, 11},
      {"2," + too_large, 12}, {too_large + ",2", 10},
  };
  for (const auto &[range, expected_col] : cases) {
    parser pg;
    size_t col = 0;
    std::string message;
    pg.set_logger([&](size_t, size_t c, const std::string &msg) {
      col = c;
      message = msg;
    });
    EXPECT_FALSE(pg.load_grammar("S <- 'a'{" + range + "}")) << range;
    EXPECT_EQ("repetition count is out of range...", message) << range;
    EXPECT_EQ(expected_col, col) << range;
  }

  parser pg("S <- 'a'{2," + largest + "}");
  ASSERT_TRUE(!!pg);
  EXPECT_FALSE(pg.parse("a"));
  EXPECT_TRUE(pg.parse("aaa"));
}

TEST(PredefinedClassTest, Posix_class_names) {
  parser pg("S <- [[:alpha:][:^digit:]]+ !.");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("ab-"));
  EXPECT_FALSE(pg.parse("1"));

  parser bad;
  EXPECT_FALSE(bad.load_grammar("S <- [[:nonesuch:]]"));
}

TEST(EscapeTest, Trailing_backslash_is_kept) {
  EXPECT_EQ("a\\", resolve_escape_sequence("a\\", 2));
}

// =============================================================================
// Grammar Rejection Tests
// =============================================================================

TEST(GrammarRejectionTest, Reject_unknown_escape_literal) {
  // An undefined escape sequence in a literal is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(S <- '\z')"));
}

TEST(GrammarRejectionTest, Reject_unknown_escape_class) {
  // An undefined escape sequence in a character class is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(S <- [\q])"));
}

TEST(GrammarRejectionTest, Reject_unknown_instruction) {
  // An unrecognized instruction in { } is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(S <- 'a' { bogus_instr })"));
}

TEST(GrammarRejectionTest, Reject_double_ignore) {
  // More than one leading ~ ignore operator is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(
    S <- ~~A
    A <- 'a'
  )"));
}

TEST(GrammarRejectionTest, Reject_duplicate_whitespace) {
  // Defining %whitespace twice is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(
    %whitespace <- [ ]*
    %whitespace <- [.]*
    S <- 'a'
  )"));
}

TEST(GrammarRejectionTest, Reject_duplicate_word) {
  // Defining %word twice is rejected.
  parser pg;
  EXPECT_FALSE(pg.load_grammar(R"(
    %word <- [a-z]+
    %word <- [0-9]+
    S <- 'a'
  )"));
}

TEST(GrammarRejectionTest, Reject_word_that_can_match_empty) {
  // A %word that can match the empty string is rejected.
  for (std::string word : {"[a-z]*", "&[a-z]", "W\nW <- [a-z]*"}) {
    parser pg;
    std::string message;
    pg.set_logger(
        [&](size_t, size_t, const std::string &msg) { message = msg; });
    EXPECT_FALSE(pg.load_grammar("S <- 'if'\n%word <- " + word)) << word;
    EXPECT_EQ("'%word' can match the empty string.", message) << word;
  }
}

TEST(GrammarRejectionTest, Accept_all_defined_escapes) {
  // All defined escapes remain valid.
  parser pg(R"(S <- '\n\t\f\v\-\^\[\]\\')");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("\n\t\f\v-^[]\\"));
}

TEST(GrammarRejectionTest, Accept_single_ignore) {
  // A single ~ ignore operator is valid.
  parser pg(R"(
    S <- ~A B
    A <- 'a'
    B <- < 'b' >
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("ab"));
}

TEST(GrammarRejectionTest, Accept_known_instruction) {
  // A recognized instruction is accepted.
  parser pg(R"(S <- < [a-z]+ > { no_ast_opt })");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("abc"));
}

TEST(EscapeTest, Hex_and_octal_escapes_are_bytes_in_literals) {
  // The bytes of U+3042, written one by one.
  for (auto g : {"S <- '\\xe3\\x81\\x82'", "S <- \"\\xe3\\x81\\x82\"",
                 "S <- '\\xe3\\x81\\x82'i", "S <- '\\343\\201\\202'",
                 "S <- '\\xe3\\x81\\x82' | 'x'"}) {
    parser pg(g);
    EXPECT_TRUE(pg.parse("\xe3\x81\x82")) << g;
  }

  parser lone("S <- '\\x80'");
  EXPECT_TRUE(lone.parse("\x80"));
  EXPECT_FALSE(lone.parse("\xc2\x80"));

  parser octal("S <- '\\377'");
  EXPECT_TRUE(octal.parse("\xff"));
  EXPECT_FALSE(octal.parse("\xc3\xbf"));

  // `\u` is still a code point.
  parser unicode("S <- '\\u3042'");
  EXPECT_TRUE(unicode.parse("\xe3\x81\x82"));
}

TEST(EscapeTest, Hex_and_octal_escapes_are_code_points_in_classes) {
  parser pg("S <- [\\x80-\\xff]");
  EXPECT_TRUE(pg.parse("\xc2\x80"));
  EXPECT_TRUE(pg.parse("\xc3\xbf"));
  EXPECT_FALSE(pg.parse("\xe3\x81\x82"));
}
