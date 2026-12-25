#include <array>
#include <chrono>
#include <gtest/gtest.h>
#include <peglib.h>
#include <sstream>

using namespace peg;

// =============================================================================
// Infinite Loop Detection Tests
// =============================================================================

TEST(InfiniteLoopTest, Infinite_loop_1) {
  parser pg(R"(
        ROOT  <- WH TOKEN* WH
        TOKEN <- [a-z0-9]*
        WH    <- [ \t]*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_2) {
  parser pg(R"(
        ROOT  <- WH TOKEN+ WH
        TOKEN <- [a-z0-9]*
        WH    <- [ \t]*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_3) {
  parser pg(R"(
        ROOT  <- WH TOKEN* WH
        TOKEN <- !'word1'
        WH    <- [ \t]*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_4) {
  parser pg(R"(
        ROOT  <- WH TOKEN* WH
        TOKEN <- &'word1'
        WH    <- [ \t]*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_5) {
  parser pg(R"(
        Numbers <- Number*
        Number <- [0-9]+ / Spacing
        Spacing <- ' ' / '\t' / '\n' / EOF # EOF is empty
        EOF <- !.
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_6) {
  parser pg(R"(
        S <- ''*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_7) {
  parser pg(R"(
        S <- A*
        A <- ''
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_8) {
  parser pg(R"(
        ROOT <- ('A' /)*
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Infinite_loop_9) {
  parser pg(R"(
        ROOT <- %recover(('A' /)*)
    )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Not_infinite_1) {
  parser pg(R"(
        Numbers <- Number* EOF
        Number <- [0-9]+ / Spacing
        Spacing <- ' ' / '\t' / '\n'
        EOF <- !.
    )");

  EXPECT_TRUE(!!pg);
}

TEST(InfiniteLoopTest, Not_infinite_2) {
  parser pg(R"(
        ROOT      <-  _ ('[' TAG_NAME ']' _)*
        # In a sequence operator, if there is at least one non-empty element, we can treat it as non-empty
        TAG_NAME  <-  (!']' .)+
        _         <-  [ \t]*
    )");

  EXPECT_TRUE(!!pg);
}

TEST(InfiniteLoopTest, Not_infinite_3) {
  parser pg(R"(
        EXPRESSION       <-  _ TERM (TERM_OPERATOR TERM)*
        TERM             <-  FACTOR (FACTOR_OPERATOR FACTOR)*
        FACTOR           <-  NUMBER / '(' _ EXPRESSION ')' _ # Recursive...
        TERM_OPERATOR    <-  < [-+] > _
        FACTOR_OPERATOR  <-  < [*/] > _
        NUMBER           <-  < [0-9]+ > _
        _                <-  [ \t\r\n]*
    )");

  EXPECT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("1 + 2 * 3"));
}

TEST(InfiniteLoopTest, whitespace) {
  parser pg(R"(
    S <- 'hello'
    %whitespace <- ('')*
  )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, word) {
  parser pg(R"(
    S <- 'hello'
    %whitespace <- ' '*
    %word <- ('')*
  )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, in_sequence) {
  parser pg(R"(
    S <- A*
    A <- 'a' B
    B <- 'a' ''*
  )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, in_prioritized_choice) {
  parser pg(R"(
    S <- A*
    A <- 'a' / 'b' B
    B <- 'a' ''*
  )");

  EXPECT_FALSE(pg);
}

TEST(InfiniteLoopTest, Left_recursion_in_repetition) {
  // The repetition reaches back to the rule it is in, and that rule can match
  // empty (by repeating nothing), so the repeated element can too.
  for (auto grammar :
       {"R <- R* 'a'?", "A <- ('x' / A)*", "A <- B* 'a'?\n B <- A"}) {
    parser pg(grammar);
    EXPECT_FALSE(pg) << grammar;
  }

  // A rule reached again is fine when the repetition consumes around it, or
  // when the rule cannot match empty.
  for (auto grammar :
       {"A <- (A 'b')* 'a'?", "S <- E*\n E <- E '+' T / T\n T <- [0-9]"}) {
    parser pg(grammar);
    EXPECT_TRUE(!!pg) << grammar;
  }
}

// The messages logged by a grammar that fails to load, a line each.
static std::string load_errors(std::string_view grammar,
                               const Rules &rules = {}) {
  parser pg;
  std::string errors;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    errors +=
        std::to_string(ln) + ":" + std::to_string(col) + ": " + msg + "\n";
  });
  EXPECT_FALSE(pg.load_grammar(grammar, rules));
  return errors;
}

// A repetition of something that can match empty is found wherever it is
// reached from: here in A, which ';' follows in the sequence S repeats, and
// at the start of the sequence S repeats.
TEST(InfiniteLoopTest, Repetition_in_a_repeated_sequence) {
  EXPECT_EQ(load_errors(R"(
    S <- (A ';')*
    A <- 'a' B*
    B <- 'b'?
  )"),
            "3:14: infinite loop is detected in 'B'.\n");

  EXPECT_EQ(load_errors("S <- (('a'?)* 'b')*"),
            "1:1: infinite loop is detected in 'S'.\n");
}

// The arguments of a macro are walked at every call, the recursive one too.
TEST(InfiniteLoopTest, Repetition_in_an_argument_of_a_recursive_call) {
  EXPECT_EQ(load_errors("S <- M('a')\nM(x) <- x ';' M((''?)*) / x"),
            "1:6: infinite loop is detected in 'M'.\n");
}

// A rule made with the combinators that repeats itself can match empty, as
// the same rule written in the grammar can.
TEST(InfiniteLoopTest, Combinator_rule_repeating_itself) {
  Definition TREE;
  TREE <= cho(seq(chr('('), zom(TREE), chr(')')), opt(chr('x')));
  EXPECT_EQ(load_errors("S <- T ';'", {{"T", TREE}}),
            "1:6: infinite loop is detected in 'T'.\n");
}

// Levels that each start with the next, in two alternatives, are walked once
// each, not once for every path down the chain.
TEST(InfiniteLoopTest, Chain_of_levels_in_a_repetition_loads_quickly) {
  std::string grammar = "S <- (E0 ';')*\nE24 <- Id\nId <- [a-z]+\n";
  for (int i = 0; i < 24; i++) {
    auto e = "E" + std::to_string(i), next = "E" + std::to_string(i + 1);
    grammar += e + " <- " + next + " 'o" + std::to_string(i) + "' " + e +
               " / " + next + "\n";
  }
  auto start = std::chrono::steady_clock::now();
  parser pg(grammar);
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(1));
  EXPECT_TRUE(!!pg);
}

TEST(InfiniteLoopTest, Back_reference_in_repetition) {
  // A back reference counts as consuming, so a run of one captured character
  // loads.
  parser pg(R"(S <- $c<[a-z]> $c*)");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse("aaaa"));
  EXPECT_FALSE(pg.parse("aab"));

  // An empty capture makes it match empty, and the repetition then stops at
  // run time.
  parser pg2(R"(S <- $e<''> $e* 'b')");
  ASSERT_TRUE(!!pg2);
  EXPECT_TRUE(pg2.parse("b"));
}

TEST(InfiniteLoopTest, Empty_match_ends_a_repetition) {
  // A grammar built with combinators is never checked for a repetition of
  // something that can match empty. Such a repetition stops at the first
  // match that consumes nothing, instead of repeating it forever.
  Definition ROOT;
  ROOT <= seq(zom(opt(chr('a'))), chr('b'));
  EXPECT_TRUE(ROOT.parse("aaab").ret);
  EXPECT_FALSE(ROOT.parse("aaac").ret);

  Definition EMPTY;
  EMPTY <= oom(lit(""));
  EXPECT_TRUE(EMPTY.parse("").ret);

  // So does a precedence rule's loop over operators and right operands.
  Definition ATOM, OP, EXPR;
  ATOM <= opt(chr('a'));
  OP <= lit("");
  PrecedenceClimbing::BinOpeInfo info;
  info[""] = {1, 'L'};
  EXPR <= pre(ATOM, OP, info, EXPR);
  Definition THEN_B;
  THEN_B <= seq(EXPR, chr('b'));
  EXPECT_TRUE(THEN_B.parse("ab").ret);
}

TEST(InfiniteLoopTest, Bounded_repetition_of_an_empty_match) {
  // Once the required minimum is met, a nullable element in a bounded
  // repetition ends the repetition at its first match that consumes nothing,
  // instead of looping up to a huge upper bound.
  parser pg(R"(S <- ''{0,1000000000})");
  ASSERT_TRUE(!!pg);
  EXPECT_TRUE(pg.parse(""));
  EXPECT_FALSE(pg.parse("a"));

  // The required minimum is still repeated that many times, even when the
  // element matches empty.
  parser pg2(R"(S <- A{3}
                 A <- 'a'?)");
  ASSERT_TRUE(!!pg2);
  size_t values = 0;
  pg2["S"] = [&](const SemanticValues &vs) { values = vs.size(); };
  EXPECT_TRUE(pg2.parse(""));
  EXPECT_EQ(3, values);

  // Past the minimum, only the match that ends the repetition leaves a value.
  parser pg3(R"(S <- A{0,3}
                 A <- 'a'?)");
  ASSERT_TRUE(!!pg3);
  pg3["S"] = [&](const SemanticValues &vs) { values = vs.size(); };
  EXPECT_TRUE(pg3.parse(""));
  EXPECT_EQ(1, values);
}

// =============================================================================
// Error Handling Tests
// =============================================================================

TEST(ErrorTest, Default_error_handling_1) {
  parser pg(R"(
    S <- '@' A B
    A <- < [a-z]+ >
    B <- 'hello' | 'world'
    %whitespace <- [ ]*
    %word       <- [a-z]
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(1:8: syntax error, unexpected 'typo', expecting <B>.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  EXPECT_FALSE(pg.parse(" @ aaa typo "));
  EXPECT_EQ(i, errors.size());
}

TEST(ErrorTest, Default_error_handling_2) {
  parser pg(R"(
    S <- '@' A B
    A <- < [a-z]+ >
    B <- 'hello' / 'world'
    %whitespace <- ' '*
    %word       <- [a-z]
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(1:8: syntax error, unexpected 'typo', expecting 'hello', 'world'.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  EXPECT_FALSE(pg.parse(" @ aaa typo "));
  EXPECT_EQ(i, errors.size());
}

static std::string syntax_error(parser &pg, const char *input) {
  std::string message;
  pg.set_logger([&](size_t, size_t, const std::string &msg) { message = msg; });
  EXPECT_FALSE(pg.parse(input));
  return message;
}

TEST(ErrorTest, Expected_tokens_of_every_failure_at_the_furthest_position) {
  parser pg(R"(
    S <- A? 'x'
    A <- 'y'
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected 'z', expecting 'y', 'x'.",
            syntax_error(pg, "z"));
}

TEST(ErrorTest, Expected_tokens_are_the_same_with_packrat) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S <- T 'x' / (U / V)? T
      T <- 'tt'
      U <- 'tu'
      V <- 'tv'
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }

    EXPECT_EQ("syntax error, unexpected 'tz', expecting 'tt', 'tu', 'tv'.",
              syntax_error(pg, "tz"));
  }
}

TEST(ErrorTest, Expected_tokens_leave_out_what_whitespace_fails_to_match) {
  parser pg(R"(
    S           <- 'a' 'b'
    %whitespace <- ([ ] / '//' [a-z]*)*
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected 'c', expecting 'b'.",
            syntax_error(pg, "a c"));
}

TEST(ErrorTest, Expected_token_is_listed_once) {
  parser pg(R"(
    S <- A 'x' / B 'y'
    A <- 'k' '+'
    B <- 'k' '+'
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected '-', expecting '+'.",
            syntax_error(pg, "k-"));
}

TEST(ErrorTest, Expected_tokens_follow_the_order_of_the_alternatives) {
  parser pg(R"(
    S <- 'ax' / 'b1' / 'cx' / 'b2' / 'ex'
  )");
  ASSERT_TRUE(!!pg);

  // 'b1' and 'b2' are tried. The next byte rules out the others.
  EXPECT_EQ(
      "syntax error, unexpected 'b9', expecting 'ax', 'b1', 'cx', 'b2', 'ex'.",
      syntax_error(pg, "b9"));
}

// What the operand of `!` fails to match is not what the input lacks: the
// keywords are not expected where an identifier is, and a keyword is the
// error where it stands, not past it, where the `[a-z]` of its `![a-z]`
// failed.
TEST(ErrorTest, Failures_inside_a_negation_are_not_expected) {
  parser pg(R"(
    S       <- 'let' Ident '=' Num
    Ident   <- !Keyword < [a-z]+ >
    Keyword <- ('if' / 'else' / 'select') ![a-z]
    Num     <- < [0-9]+ >
    %whitespace <- [ ]*
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected '1', expecting <Ident>.",
            syntax_error(pg, "let 1 = 1"));
  EXPECT_EQ("syntax error, unexpected 'select', expecting <Ident>.",
            syntax_error(pg, "let select = 1"));
}

// Nor is a message given in the operand of `!` the error: End's message is
// not what "/*a*/x" lacks.
TEST(ErrorTest, Messages_inside_a_negation_are_not_reported) {
  parser pg(R"(
    S   <- Cmt 'x' ';'
    Cmt <- '/*' (!End .)* End
    End <- '*/' { error_message "unterminated comment" }
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, expecting ';'.", syntax_error(pg, "/*a*/x"));
  EXPECT_EQ("unterminated comment", syntax_error(pg, "/*a"));
}

// A recovery in the operand of `!` reports nothing, and the parse has not
// recovered from anything: Pair recovers there, so `!` fails, and "ac"
// matches the other way.
TEST(ErrorTest, Recovery_inside_a_negation_reports_nothing) {
  parser pg(R"(
    S    <- !(Pair / 'x') 'q' / 'a' 'c'
    Pair <- 'a' 'b'^b 'c'
    b    <- ''
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_TRUE(pg.parse("ac"));
  size_t errors = 0;
  pg.set_logger([&](size_t, size_t, const std::string &) { errors++; });
  EXPECT_TRUE(pg.parse("ac"));
  EXPECT_EQ(0u, errors);
}

// A memo made in the operand of `!` notes nothing, so it is not reused
// outside it: E's match made there is not, and K, parsed outside too, makes
// no packrat memo there. Reused outside, they would list none of what
// trying them again expects.
TEST(ErrorTest, Memo_made_inside_a_negation_is_not_reused_outside) {
  parser lr(R"(
    S <- !(E 'x') 'y' / E ';'
    E <- E '+' N / N
    N <- [0-9]
  )");
  ASSERT_TRUE(!!lr);
  EXPECT_EQ("syntax error, expecting <N>.", syntax_error(lr, "1+"));

  parser pk(R"(
    S <- !K 'x' / K
    K <- 'a' 'b'
  )");
  ASSERT_TRUE(!!pk);
  pk.enable_packrat_parsing();
  EXPECT_EQ("syntax error, unexpected 'c', expecting 'b'.",
            syntax_error(pk, "ac"));
}

// After other start rules, C's analysis does not index every rule it
// reaches. One it does not index is taken to be parsed outside `!` too, and
// so are the rules reached through it, X here, which then make no memo in
// the operand of `!` either.
TEST(ErrorTest, Memo_made_inside_a_negation_after_other_start_rules) {
  for (auto others_first : {false, true}) {
    parser pg(R"(
      S <- 's'
      C <- P (!(Q 'x') 'y' / Q ';')
      A <- P
      B <- Q
      P <- 'p'
      Q <- X
      X <- X '+' N / N
      N <- [0-9]
    )");
    ASSERT_TRUE(!!pg);
    if (others_first) {
      EXPECT_TRUE(pg["A"].parse("p").ret);
      EXPECT_TRUE(pg["B"].parse("1").ret);
    }

    std::string message;
    Log log = [&](size_t, size_t, const std::string &msg, const std::string &) {
      message = msg;
    };
    const char *input = "p1+;";
    auto r = pg["C"].parse(input, nullptr, log);
    EXPECT_FALSE(r.ret);
    r.error_info.output_log(log, input, strlen(input));
    EXPECT_EQ("syntax error, unexpected ';', expecting <N>.", message)
        << others_first;
  }
}

// A parse that keeps failing at one position expects the same few tokens
// over and over.
TEST(ErrorTest, Expected_tokens_of_many_failures_at_one_position) {
  parser pg(R"(
    S <- N{1000} 'z'
    N <- 'p'? 'q'?
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected 'y', expecting 'p', 'q', 'z'.",
            syntax_error(pg, "y"));
}

TEST(ErrorTest, Default_error_handling_fiblang) {
  parser pg(R"(
    # Syntax
    START             ← STATEMENTS
    STATEMENTS        ← (DEFINITION / EXPRESSION)*
    DEFINITION        ← 'def' ↑ Identifier '(' Identifier ')' EXPRESSION
    EXPRESSION        ← TERNARY
    TERNARY           ← CONDITION ('?' EXPRESSION (':' / %recover(col)) EXPRESSION)?
    CONDITION         ← INFIX (ConditionOperator INFIX)?
    INFIX             ← CALL (InfixOperator CALL)*
    CALL              ← PRIMARY ('(' EXPRESSION ')')?
    PRIMARY           ← FOR / Identifier / '(' ↑ EXPRESSION ')' / Number
    FOR               ← 'for' ↑ Identifier 'from' Number 'to' Number EXPRESSION

    # Token
    ConditionOperator ← '<'
    InfixOperator     ← '+' / '-'
    Identifier        ← !Keyword < [a-zA-Z][a-zA-Z0-9_]* >
    Number            ← < [0-9]+ >
    Keyword           ← 'def' / 'for' / 'from' / 'to'

    %whitespace       ← [ \t\r\n]*
    %word             ← [a-zA-Z]

    col ← '' { error_message "missing colon." }
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(4:7: syntax error, unexpected 'frm', expecting 'from'.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  EXPECT_FALSE(pg.parse(R"(def fib(x)
  x < 2 ? 1 : fib(x - 2) + fib(x - 1)

for n frm 1 to 30
  puts(fib(n))
  )"));
  EXPECT_EQ(i, errors.size());
}

TEST(ErrorTest, Error_recovery_1) {
  parser pg(R"(
START      <- __? SECTION*

SECTION    <- HEADER __ ENTRIES __?

HEADER     <- '[' _ CATEGORY (':' _  ATTRIBUTES)? ']'^header

CATEGORY   <- < [-_a-zA-Z0-9\u0080-\uFFFF ]+ > _
ATTRIBUTES <- ATTRIBUTE (',' _ ATTRIBUTE)*
ATTRIBUTE  <- < [-_a-zA-Z0-9\u0080-\uFFFF]+ > _

ENTRIES    <- (ENTRY (__ ENTRY)*)? { no_ast_opt }

ENTRY      <- ONE_WAY PHRASE ('|' _ PHRASE)* !'='
            / PHRASE ('|' _ PHRASE)+ !'='
            / %recover(entry)

ONE_WAY    <- PHRASE '=' _
PHRASE     <- WORD (' ' WORD)* _
WORD       <- < (![ \t\r\n=|[\]#] .)+ >

~__        <- _ (comment? nl _)+
~_         <- [ \t]*

comment    <- ('#' (!nl .)*)
nl         <- '\r'? '\n'

header <- (!__ .)* { error_message "invalid section header, missing ']'." }
entry  <- (!(__ / HEADER) .)+ { error_message "invalid entry." }
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(3:1: invalid entry.)",
      R"(7:1: invalid entry.)",
      R"(10:11: invalid section header, missing ']'.)",
      R"(18:1: invalid entry.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  pg.enable_ast();

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(pg.parse(R"([Section 1]
111 = 222 | 333
aaa || bbb
ccc = ddd

[Section 2]
eee
fff | ggg

[Section 3
hhh | iii

[Section 日本語]
ppp | qqq

[Section 4]
jjj | kkk
lll = mmm | nnn = ooo

[Section 5]
rrr | sss

  )",
                        ast));

  EXPECT_EQ(i, errors.size());
  EXPECT_FALSE(ast);
}

TEST(ErrorTest, Error_recovery_2) {
  parser pg(R"(
    START <- ENTRY ((',' ENTRY) / %recover((!(',' / Space) .)+))* (_ / %recover(.*))
    ENTRY <- '[' ITEM (',' ITEM)* ']'
    ITEM  <- WORD / NUM / %recover((!(',' / ']') .)+)
    NUM   <- [0-9]+ ![a-z]
    WORD  <- '"' [a-z]+ '"'

    ~_    <- Space*
    Space <- [ \n]
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(1:6: syntax error, unexpected ']', expecting ','.)",
      R"(1:18: syntax error, unexpected 'z', expecting <NUM>.)",
      R"(1:24: syntax error, unexpected ',', expecting <WORD>, '"'.)",
      R"(1:31: syntax error, unexpected 'ccc', expecting '"', <NUM>.)",
      R"(1:38: syntax error, unexpected 'ddd', expecting '"', <NUM>.)",
      R"(1:55: syntax error, unexpected ']', expecting <WORD>, '"'.)",
      R"(1:58: syntax error, unexpected '\n', expecting '"', <NUM>.)",
      R"(2:3: syntax error, expecting ',', ']'.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  pg.enable_ast();

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(
      pg.parse(R"([000]],[111],[222z,"aaa,"bbb",ccc"],[ddd",444,555,"eee],[
  )",
               ast));
  EXPECT_EQ(i, errors.size());

  EXPECT_FALSE(ast);
}

TEST(ErrorTest, Error_recovery_3) {
  parser pg(R"~(
# Grammar
START      <- __? SECTION*

SECTION    <- HEADER __ ENTRIES __?

HEADER     <- '['^missing_bracket _ CATEGORY (':' _  ATTRIBUTES)? ']'^missing_bracket ___

CATEGORY   <- < (&[-_a-zA-Z0-9\u0080-\uFFFF ] (![\u0080-\uFFFF])^vernacular_char .)+ > _
ATTRIBUTES <- ATTRIBUTE (',' _ ATTRIBUTE)*
ATTRIBUTE  <- < [-_a-zA-Z0-9]+ > _

ENTRIES    <- (ENTRY (__ ENTRY)*)? { no_ast_opt }

ENTRY      <- ONE_WAY PHRASE^expect_phrase (or _ PHRASE^expect_phrase)* ___
            / PHRASE (or^missing_or _ PHRASE^expect_phrase) (or _ PHRASE^expect_phrase)* ___ { no_ast_opt }

ONE_WAY    <- PHRASE assign _
PHRASE     <- WORD (' ' WORD)* _ { no_ast_opt }
WORD       <- < (![ \t\r\n=|[\]#] (![*?] / %recover(wildcard)) .)+ >

~assign    <- '=' ____
~or        <- '|' (!'|')^duplicate_or ____

~_         <- [ \t]*
~__        <- _ (comment? nl _)+
~___       <- (!operators)^invalid_ope
~____      <- (!operators)^invalid_ope_comb

operators  <- [|=]+
comment    <- ('#' (!nl .)*)
nl         <- '\r'? '\n'

# Recovery
duplicate_or     <- skip_puncs { error_message "Duplicate OR operator (|)" }
missing_or       <- '' { error_message "Missing OR operator (|)" }
missing_bracket  <- skip_puncs { error_message "Missing opening/closing square bracket" }
expect_phrase    <- skip { error_message "Expect phrase" }
invalid_ope_comb <- skip_puncs { error_message "Use of invalid operator combination" }
invalid_ope      <- skip { error_message "Use of invalid operator" }
wildcard         <- '' { error_message "Wildcard characters (%c) should not be used" }
vernacular_char  <- '' { error_message "Section name %c must be in English" }

skip             <- (!(__) .)*
skip_puncs       <- [|=]* _
  )~");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(3:7: Wildcard characters (*) should not be used)",
      R"(4:6: Wildcard characters (?) should not be used)",
      R"(5:6: Duplicate OR operator (|))",
      R"(9:4: Missing OR operator (|))",
      R"(11:16: Expect phrase)",
      R"(13:11: Missing opening/closing square bracket)",
      R"(16:10: Section name 日 must be in English)",
      R"(16:11: Section name 本 must be in English)",
      R"(16:12: Section name 語 must be in English)",
      R"(16:13: Section name で must be in English)",
      R"(16:14: Section name す must be in English)",
      R"(21:17: Use of invalid operator)",
      R"(24:10: Use of invalid operator combination)",
      R"(26:10: Missing OR operator (|))",
      R"(28:3: Missing opening/closing square bracket)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  pg.enable_ast();

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(pg.parse(R"([Section 1]
111 = 222 | 333
AAA BB* | CCC
AAA B?B | CCC
aaa || bbb
ccc = ddd

[Section 2]
eee
fff | ggg
fff | ggg 111 |

[Section 3
hhh | iii

[Section 日本語です]
ppp | qqq

[Section 4]
jjj | kkk
lll = mmm | nnn = ooo

[Section 5]
ppp qqq |= rrr

Section 6]
sss | ttt
  )",
                        ast));

  EXPECT_EQ(i, errors.size());
  EXPECT_FALSE(ast);
}

TEST(ErrorTest, Error_recovery_Java) {
  parser pg(R"(
Prog       ← PUBLIC CLASS NAME LCUR PUBLIC STATIC VOID MAIN LPAR STRING LBRA RBRA NAME RPAR BlockStmt RCUR
BlockStmt  ← LCUR (Stmt)* RCUR^rcblk
Stmt       ← IfStmt / WhileStmt / PrintStmt / DecStmt / AssignStmt / BlockStmt
IfStmt     ← IF LPAR Exp RPAR Stmt (ELSE Stmt)?
WhileStmt  ← WHILE LPAR Exp RPAR Stmt
DecStmt    ← INT NAME (ASSIGN Exp)? SEMI
AssignStmt ← NAME ASSIGN Exp SEMI^semia
PrintStmt  ← PRINTLN LPAR Exp RPAR SEMI
Exp        ← RelExp (EQ RelExp)*
RelExp     ← AddExp (LT AddExp)*
AddExp     ← MulExp ((PLUS / MINUS) MulExp)*
MulExp     ← AtomExp ((TIMES / DIV) AtomExp)*
AtomExp    ← LPAR Exp RPAR / NUMBER / NAME

NUMBER     ← < [0-9]+ >
NAME       ← < [a-zA-Z_][a-zA-Z_0-9]* >

~LPAR       ← '('
~RPAR       ← ')'
~LCUR       ← '{'
~RCUR       ← '}'
~LBRA       ← '['
~RBRA       ← ']'
~SEMI       ← ';'

~EQ         ← '=='
~LT         ← '<'
~ASSIGN     ← '='

~IF         ← 'if'
~ELSE       ← 'else'
~WHILE      ← 'while'

PLUS       ← '+'
MINUS      ← '-'
TIMES      ← '*'
DIV        ← '/'

CLASS      ← 'class'
PUBLIC     ← 'public'
STATIC     ← 'static'

VOID       ← 'void'
INT        ← 'int'

MAIN       ← 'main'
STRING     ← 'String'
PRINTLN    ← 'System.out.println'

%whitespace ← [ \t\n]*
%word       ← NAME

# Throw operator labels
rcblk      ← SkipToRCUR { error_message "missing end of block." }
semia      ← '' { error_message "missing semicolon in assignment." }

# Recovery expressions
SkipToRCUR ← (!RCUR (LCUR SkipToRCUR / .))* RCUR
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(8:5: missing semicolon in assignment.)",
      R"(8:6: missing end of block.)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  pg.enable_ast();

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(pg.parse(R"(public class Example {
  public static void main(String[] args) {
    int n = 5;
    int f = 1;
    while(0 < n) {
      f = f * n;
      n = n - 1
    };
    System.out.println(f);
  }
}
  )",
                        ast));

  EXPECT_FALSE(ast);
}

// A rule's message stands for its failure where that failure is the error.
// Op fails at the end of every expression; the error is past it, where '+'
// lacks its number.
TEST(ErrorTest, Message_of_a_failure_behind_the_error_is_not_given) {
  parser pg(R"(
    S  <- E ';' E ';'
    E  <- N (Op N)*
    Op <- [+-] { error_message "expected an operator" }
    N  <- [0-9]+
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected ';', expecting <N>.",
            syntax_error(pg, "1+2;3+;"));
  EXPECT_EQ("expected an operator", syntax_error(pg, "1;2"));
}

// Nor does a message given by an alternative tried later hide the error an
// earlier one went further to.
TEST(ErrorTest, Message_of_a_later_alternative_does_not_hide_the_error) {
  parser pg(R"(
    S      <- Assign / Call
    Assign <- Name '=' Num ';'
    Call   <- Name Args ';'
    Args   <- '(' ')' { error_message "bad arguments" }
    Name   <- [a-z]+
    Num    <- [0-9]+
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected '+', expecting <Num>, ';'.",
            syntax_error(pg, "x=1+"));
  EXPECT_EQ("bad arguments", syntax_error(pg, "x(;"));
}

// The message of a label whose recovery fails stands for the failure of what
// the label is on, however far that went, and for no other.
TEST(ErrorTest, Message_of_a_label_that_does_not_recover) {
  auto error = [](const std::string &expression, const char *input) {
    parser pg("S <- " + expression + R"(
      X   <- 'a' 'b'
      err <- 'z' { error_message "bad X" }
      all <- .* { error_message "bad X" }
    )");
    EXPECT_TRUE(!!pg) << expression;
    return syntax_error(pg, input);
  };
  const auto expects_c = "syntax error, unexpected 'd', expecting 'c'.";

  // An alternative tried before went further.
  EXPECT_EQ(expects_c, error("'ab' 'c' / 'x'^err", "abd"));
  EXPECT_EQ(expects_c, error("'ab' 'c' / ('x' / %recover(err))", "abd"));

  // The failure is that of what the label is on.
  EXPECT_EQ("bad X", error("'x'^err", "ab"));
  EXPECT_EQ("bad X", error("X^err", "ac"));
  EXPECT_EQ("bad X", error("X / %recover(err)", "ac"));
  EXPECT_EQ("bad X", error("'ab' 'c' / X^err", "ac"));

  // A recovered error is reported where the label is.
  EXPECT_EQ("bad X", error("'ab' 'c' / 'x'^all", "abd"));
}

TEST(ErrorTest, Message_of_a_label_in_the_whitespace_that_does_not_recover) {
  parser pg(R"(
    S           <- T 'z' / 'x' 'w'
    T           <- < 'x' '/*b' >
    %whitespace <- ([ ] / Comment)*
    Comment     <- '/*' [a]* '*/'^err
    err         <- 'z' { error_message "unterminated comment" }
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected 'q', expecting 'z'.",
            syntax_error(pg, "x/*bq"));
}

// The whitespace skipped after its last token is no part of a capture, and
// whitespace that it matches itself is.
TEST(ErrorTest, Capture_leaves_out_the_whitespace_skipped_after_it) {
  const std::vector<std::array<std::string, 3>> cases = {
      {"S <- $x<ID> '!'^err", "ab  1", "ab"},
      {"S <- $x<'ab'> '!'^err", "ab  1", "ab"},
      {"S <- $x<ID ID> '!'^err", "ab cd  1", "ab cd"},
      {"S <- $x<[a-z ]+> '!'^err", "ab  1", "ab  "},
      {"S <- $x<< 'ab' ' ' >> '!'^err", "ab  1", "ab "},
      {"S <- ID $x<'x'?> '!'^err", "ab  1", ""},
      // What was skipped in an alternative that failed
      {"S <- ID '=' / $x<[a-z ]+> '!'^err", "ab  1", "ab  "},
      {"S <- $x<ID ('=' '=')?> '!'^err", "ab = 1", "ab"},
      // A match reused at the same position
      {"S <- ID '=' / $x<ID> '!'^err", "ab  1", "ab"},
      {"S <- $x<L> '!'^err", "ab + cd + 1", "ab + cd"},
      {"S <- L '=' / $x<L> '!'^err", "ab + cd  1", "ab + cd"},
      {"S <- $x<K> '!'^err", "ab  1", "ab  "},
      // A seed captured while it grows
      {"S <- I '!'^err  I <- J '+' ID / ID  J <- J 'x' / $x<I>", "ab x + cd  1",
       "ab"},
      {"S <- A '!'  A <- $x<A> '+'^err / ID", "ab  1", "ab"},
      {"S <- A '!'  A <- &A $x<[a-z ]+> '1'^err / ID", "ab  2", "ab  "},
      // An empty match reused after another one
      {"S <- [a-z ]+ E '=' / $x<ID E> '!'^err", "ab  1", "ab"},
      {"S <- ID E '=' / $x<[a-z ]+ E> '!'^err", "ab  1", "ab  "},
      {"S <- [a-z ]+ M '=' / $x<ID M> '!'^err", "ab  1", "ab"},
      {"S <- ID M '=' / $x<[a-z ]+ M> '!'^err", "ab  1", "ab  "},
  };
  for (const auto &[rule, input, captured] : cases) {
    for (auto packrat : {false, true}) {
      parser pg(rule + R"(
        L   <- L '+' ID / ID
        ID  <- < [a-z]+ >
        K   <- !K [a-z ]+ / ID
        E   <- 'q' 'r' / 'q' / ''
        M   <- M 'q' / ''
        err <- '' { error_message "[%{x}]" }
        %whitespace <- [ ]*
      )");
      ASSERT_TRUE(!!pg) << rule;
      if (packrat) { pg.enable_packrat_parsing(); }
      std::vector<std::string> messages;
      pg.set_logger([&](size_t, size_t, const std::string &msg) {
        messages.push_back(msg);
      });
      pg.parse(input);
      ASSERT_FALSE(messages.empty()) << rule;
      EXPECT_EQ("[" + captured + "]", messages[0]) << rule << packrat;
    }
  }
}

TEST(ErrorTest, Capture_keeps_its_whitespace_without_a_whitespace_rule) {
  parser pg(R"(
    S   <- $x< < ' ' 'x' ' ' > > '!'^err
    err <- '' { error_message "[%{x}]" }
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("[ x ]", syntax_error(pg, " x y"));
}

TEST(ErrorTest, Message_of_a_label_reads_no_capture_of_its_recovery) {
  parser pg(R"(
    S   <- $x<'a'> 'x'^err
    err <- $x<.*> { error_message "after '%{x}'" }
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("after 'a'", syntax_error(pg, "abd"));
}

// Nothing in the whitespace gives a message: Comment fails wherever the
// whitespace stops.
TEST(ErrorTest, Message_of_a_whitespace_rule_is_not_given) {
  parser pg(R"(
    S       <- 'a' 'c'
    %whitespace <- ([ \t\n] / Comment)*
    Comment <- '/*' (!'*/' .)* '*/' { error_message "unterminated comment" }
  )");
  ASSERT_TRUE(!!pg);

  EXPECT_EQ("syntax error, unexpected 'b', expecting 'c'.",
            syntax_error(pg, "a b"));
  EXPECT_EQ("syntax error, unexpected 'b', expecting 'c'.",
            syntax_error(pg, "a /* x */ b"));
}

// A recovery label reports an unterminated comment in the whitespace.
TEST(ErrorTest, Recovery_in_the_whitespace_reports_its_message) {
  parser labeled(R"(
    S       <- 'a' 'c'
    %whitespace <- ([ \t\n] / Comment)*
    Comment <- '/*' (!'*/' .)* '*/'^unterminated
    unterminated <- '' { error_message "unterminated comment" }
  )");
  ASSERT_TRUE(!!labeled);
  EXPECT_EQ("unterminated comment", syntax_error(labeled, "a /* x"));
}

TEST(ErrorTest, Error_message_with_rule_instruction) {
  parser pg(R"(
START       <- (LINE (ln LINE)*)? ln?

LINE        <- STR '=' CODE

CODE        <- HEX / DEC { error_message 'code format error...' }
HEX         <- < [a-f0-9]+ 'h' >
DEC         <- < [0-9]+ >

STR         <- < [a-z0-9]+ >

~ln         <- [\r\n]+
%whitespace <- [ \t]*
  )");

  EXPECT_TRUE(!!pg);

  std::vector<std::string> errors{
      R"(2:5: code format error...)",
  };

  size_t i = 0;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    std::stringstream ss;
    ss << ln << ":" << col << ": " << msg;
    EXPECT_EQ(errors[i++], ss.str());
  });

  EXPECT_FALSE(pg.parse(R"(1 = ah
2 = b
3 = ch
  )"));
  EXPECT_EQ(i, errors.size());
}

// =============================================================================
// Error Message Quality Tests
// =============================================================================

TEST(ErrorMsgTest, Error_with_expected_literals) {
  parser pg(R"(
    S <- 'hello' ('world' / 'there' / 'friend')
    %whitespace <- [ ]*
  )");
  EXPECT_TRUE(pg);

  std::string error_msg;
  pg.set_logger(
      [&](size_t, size_t, const std::string &msg) { error_msg = msg; });

  EXPECT_FALSE(pg.parse("hello xyz"));
  // Error should mention expected alternatives
  EXPECT_FALSE(error_msg.empty());
}

TEST(ErrorMsgTest, Error_at_correct_position) {
  parser pg(R"(
    S <- 'abc' 'def' 'ghi'
  )");
  EXPECT_TRUE(pg);

  size_t err_col = 0;
  pg.set_logger(
      [&](size_t, size_t col, const std::string &) { err_col = col; });

  EXPECT_FALSE(pg.parse("abcdefXXX"));
  EXPECT_EQ(7, err_col); // Error at position of 'XXX'
}

TEST(ErrorMsgTest, Error_with_dictionary) {
  parser pg(R"(
    S <- 'select' KEYWORD
    KEYWORD <- 'from' | 'where' | 'join'
    %whitespace <- [ ]*
  )");
  EXPECT_TRUE(pg);

  std::string error_msg;
  pg.set_logger(
      [&](size_t, size_t, const std::string &msg) { error_msg = msg; });

  EXPECT_FALSE(pg.parse("select xyz"));
  EXPECT_FALSE(error_msg.empty());
}

// =============================================================================
// Whitespace Edge Cases

// =============================================================================
// Cut Operator Tests
// =============================================================================

TEST(CutTest, Basic_backtrack_prevention) {
  parser pg(R"(
    S <- A / B
    A <- 'a' ↑ 'b'
    B <- 'a' 'c'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("ab"));
  // After 'a' matches in A and cut fires, B should NOT be tried
  EXPECT_FALSE(pg.parse("ac"));
}

TEST(CutTest, Without_cut_allows_backtrack) {
  parser pg(R"(
    S <- A / B
    A <- 'a' 'b'
    B <- 'a' 'c'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("ab"));
  // Without cut, backtrack to B works
  EXPECT_TRUE(pg.parse("ac"));
}

TEST(CutTest, Cut_in_sequence_with_multiple_alternatives) {
  parser pg(R"(
    S <- A / B / C
    A <- 'x' ↑ 'a'
    B <- 'x' 'b'
    C <- 'y' 'c'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("xa"));
  // Cut in A prevents trying B
  EXPECT_FALSE(pg.parse("xb"));
  // C is unrelated branch, should still work
  EXPECT_TRUE(pg.parse("yc"));
}

TEST(CutTest, Cut_in_nested_rules) {
  parser pg(R"(
    S    <- STMT*
    STMT <- IF / ASSIGN
    IF   <- 'if' ↑ EXPR 'then' EXPR
    ASSIGN <- NAME '=' EXPR
    EXPR <- NAME / NUM
    NAME <- < [a-z]+ >
    NUM  <- < [0-9]+ >
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("if x then 1"));
  EXPECT_TRUE(pg.parse("x = 1"));
  // 'if' matched, cut fires, then expects EXPR which fails
  EXPECT_FALSE(pg.parse("if"));
}

TEST(CutTest, Cut_does_not_affect_outer_choice) {
  // Cut only affects the immediate choice level
  parser pg(R"(
    S <- INNER / 'fallback'
    INNER <- A / B
    A <- 'a' ↑ 'x'
    B <- 'a' 'y'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("ax"));
  // Cut in INNER prevents B, but INNER fails, so outer 'fallback' can be tried
  EXPECT_TRUE(pg.parse("fallback"));
}

// A predicate keeps the cuts and the recoveries in it: Decl committing to
// itself inside `!` commits no choice around the `!`, so "let x;" is tried
// as the other declaration.
TEST(CutTest, Cut_in_a_predicate_commits_no_choice_around_it) {
  const auto rules = R"(
    Item <- !Decl Expr ';' / 'let' Name ';' / Decl
    Expr <- Name / [0-9]+
    Name <- < [a-z]+ >
    %whitespace <- [ ]*
  )";
  for (auto decl : {"Decl <- 'let' ↑ Name '=' Expr ';'",
                    "Decl <- 'let' Name '='^eq Expr ';'\neq <- ''"}) {
    for (auto packrat : {false, true}) {
      parser pg(std::string(rules) + decl);
      ASSERT_TRUE(!!pg) << decl;
      if (packrat) { pg.enable_packrat_parsing(); }

      EXPECT_TRUE(pg.parse("let x;")) << decl << packrat;
      EXPECT_TRUE(pg.parse("let x = 1;")) << decl << packrat;
    }
  }
}

TEST(CutTest, Cut_with_error_message) {
  parser pg(R"(
    S <- 'begin' ↑ BODY 'end'
    BODY <- < [a-z]+ >
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  std::string error_msg;
  pg.set_logger(
      [&](size_t, size_t, const std::string &msg) { error_msg = msg; });

  EXPECT_TRUE(pg.parse("begin hello end"));
  EXPECT_FALSE(pg.parse("begin"));
  EXPECT_FALSE(error_msg.empty());
}

TEST(CutTest, Cut_with_repetition) {
  parser pg(R"(
    S    <- ITEM+
    ITEM <- 'a' ↑ 'b' / 'c' 'd'
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("ab ab"));
  EXPECT_TRUE(pg.parse("cd"));
  // First ITEM matches 'ab', second starts 'a' → cut → fails on 'c'
  EXPECT_FALSE(pg.parse("ab ac"));
}

TEST(CutTest, Cut_is_kept_across_a_label) {
  // `'x'^l` is a choice of its own (`'x' / %recover(l)`), which must not
  // clear the cut made before it.
  parser pg(R"(
    S <- 'a' ↑ 'x'^l 'y' / 'a' 'x' 'z'
    l <- 'q'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("axy"));
  EXPECT_FALSE(pg.parse("axz"));
}

TEST(CutTest, Label_after_cut_still_recovers) {
  parser pg(R"(
    S    <- 'a' ↑ ITEM^err 'c' / 'a' 'd'
    ITEM <- 'b'
    err  <- '' { error_message "expected 'b'" }
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("abc"));

  std::string error_msg;
  pg.set_logger(
      [&](size_t, size_t, const std::string &msg) { error_msg = msg; });
  EXPECT_FALSE(pg.parse("axc"));
  EXPECT_EQ("expected 'b'", error_msg);
}

// A cut matches empty, so what follows it starts where the cut is.
TEST(CutTest, Matches_empty) {
  // Used to recurse until the stack overflowed.
  parser macro("S <- M('x')\nM(x) <- 'a' / ↑ !M('b')");
  ASSERT_TRUE(macro);
  EXPECT_FALSE(macro.parse("b"));

  parser loop;
  EXPECT_FALSE(loop.load_grammar("S <- (↑ / 'a')*"));
}

// =============================================================================
// Recovery Operator Tests
// =============================================================================

// =============================================================================
// Recovery Operator Tests
// =============================================================================

TEST(RecoveryTest, Basic_recovery_with_named_error) {
  parser pg(R"(
    S    <- 'a' ITEM^err 'c'
    ITEM <- 'b'
    err  <- '' { error_message "expected 'b'" }
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("abc"));

  std::string error_msg;
  pg.set_logger(
      [&](size_t, size_t, const std::string &msg) { error_msg = msg; });
  EXPECT_FALSE(pg.parse("axc"));
  EXPECT_EQ("expected 'b'", error_msg);
}

TEST(RecoveryTest, Recovery_in_list_pattern) {
  parser pg(R"(
    S     <- ITEM (',' ITEM)*
    ITEM  <- NUM / %recover((!(',' / !.) .)+)
    NUM   <- < [0-9]+ >
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("1, 2, 3"));

  size_t error_count = 0;
  pg.set_logger([&](size_t, size_t, const std::string &) { error_count++; });
  // 'abc' triggers recovery, then continues parsing
  EXPECT_FALSE(pg.parse("1, abc, 3"));
  EXPECT_GT(error_count, 0);
}

TEST(RecoveryTest, Multiple_recovery_points) {
  parser pg(R"(
    PROGRAM <- STMT*
    STMT    <- ASSIGN / %recover((!'\n' .)* '\n')
    ASSIGN  <- NAME '=' NUM ';'
    NAME    <- < [a-z]+ >
    NUM     <- < [0-9]+ >
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  size_t error_count = 0;
  pg.set_logger([&](size_t, size_t, const std::string &) { error_count++; });
  EXPECT_FALSE(pg.parse("x = 1;\nbad line\ny = 2;\n"));
  EXPECT_GT(error_count, 0);
}

TEST(RecoveryTest, Recovery_with_AST) {
  parser pg(R"(
    S    <- ITEM+
    ITEM <- NUM / %recover([^0-9 \t\r\n]+)
    NUM  <- < [0-9]+ >
    %whitespace <- [ \t]*
  )");
  EXPECT_TRUE(pg);

  pg.enable_ast();

  size_t error_count = 0;
  pg.set_logger([&](size_t, size_t, const std::string &) { error_count++; });

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(pg.parse("123 abc 456", ast));
  EXPECT_GT(error_count, 0);
}

// %recover takes one expression. A slip in what was meant as that expression
// is a syntax error where the slip is, as in a macro call, not a complaint
// about the count.
TEST(RecoveryTest, Recover_takes_one_expression) {
  struct Case {
    const char *grammar;
    const char *error;
  };
  for (const auto &[grammar, error] : std::initializer_list<Case>{
           {"S <- 'x' / %recover\n", "1:12 incorrect number of arguments."},
           {"S <- 'x' / %recover('a', 'b')\n",
            "1:12 incorrect number of arguments."},
           {"S <- 'x' / %recover(T})\nT <- 'y'\n", "1:22 syntax error"},
       }) {
    parser pg;
    std::string message;
    pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
      message = std::to_string(ln) + ":" + std::to_string(col) + " " + msg;
    });
    EXPECT_FALSE(pg.load_grammar(grammar)) << grammar;
    EXPECT_EQ(error, message) << grammar;
  }
}

// =============================================================================
// Structured Error Report Tests (ErrorReporter / %{name} placeholder)
// =============================================================================

TEST(ErrorReporterTest, Custom_message_report) {
  parser pg(R"(
    Enums <- Enum*
    Enum  <- 'enum' $name<NAME> '{' NAME+^enum_count '}'
    NAME  <- < [A-Za-z_][A-Za-z0-9_]* >
    %whitespace <- [ \t\r\n]*
    enum_count <- '' { error_message "enum '%{name}' is empty" }
  )");
  ASSERT_TRUE(!!pg);

  ErrorReport report;
  pg.set_error_reporter([&](const ErrorReport &r) { report = r; });
  EXPECT_FALSE(pg.parse("enum Color { }"));

  EXPECT_EQ(1, report.line);
  EXPECT_EQ(14, report.col);
  EXPECT_EQ(13, report.position);
  EXPECT_EQ("enum_count", report.label);
  EXPECT_EQ("enum 'Color' is empty", report.message);
}

TEST(ErrorReporterTest, Syntax_error_report) {
  parser pg(R"(
    Enum <- 'enum' NAME '{' NAME '}'
    NAME <- < [A-Za-z_][A-Za-z0-9_]* >
    %whitespace <- [ \t\r\n]*
  )");
  ASSERT_TRUE(!!pg);

  ErrorReport report;
  pg.set_error_reporter([&](const ErrorReport &r) { report = r; });
  EXPECT_FALSE(pg.parse("enum 123 {}"));

  EXPECT_EQ("123", report.unexpected_token);
  ASSERT_EQ(1, report.expected_rules.size());
  EXPECT_EQ("NAME", report.expected_rules[0]);
  EXPECT_TRUE(report.expected_literals.empty());
  EXPECT_TRUE(report.message.empty());
}

TEST(ErrorReporterTest, Expected_literals_report) {
  parser pg(R"(S <- 'a' ('b' / 'c'))");
  ASSERT_TRUE(!!pg);

  ErrorReport report;
  pg.set_error_reporter([&](const ErrorReport &r) { report = r; });
  EXPECT_FALSE(pg.parse("ax"));

  ASSERT_EQ(2, report.expected_literals.size());
  EXPECT_EQ("b", report.expected_literals[0]);
  EXPECT_EQ("c", report.expected_literals[1]);
}

TEST(ErrorReporterTest, Expected_back_reference_report) {
  parser pg(R"(S <- $q<[a-z]+> ':' ($q 'x' / $q 'y'))");
  ASSERT_TRUE(!!pg);

  // The captured text is freed when the parse ends, before the report. Both
  // alternatives expect the same text, which is reported once.
  std::string message;
  pg.set_logger([&](size_t, size_t, const std::string &msg) { message = msg; });
  ErrorReport report;
  pg.set_error_reporter([&](const ErrorReport &r) { report = r; });
  EXPECT_FALSE(pg.parse("ab:ac"));

  EXPECT_EQ("syntax error, unexpected 'ac', expecting 'ab'.", message);
  ASSERT_EQ(1, report.expected_literals.size());
  EXPECT_EQ("ab", report.expected_literals[0]);
}

TEST(ErrorReporterTest, Works_together_with_logger) {
  parser pg("S <- 'a' 'b'");
  ASSERT_TRUE(!!pg);

  auto logs = 0, reports = 0;
  pg.set_logger([&](size_t, size_t, const std::string &, const std::string &) {
    logs++;
  });
  pg.set_error_reporter([&](const ErrorReport &) { reports++; });
  EXPECT_FALSE(pg.parse("ax"));
  EXPECT_EQ(1, logs);
  EXPECT_EQ(1, reports);
}

TEST(ErrorReporterTest, Multiple_reports_with_recovery) {
  parser pg(R"(
    START <- ENTRY+
    ENTRY <- '[' NUM^num ']'
    NUM   <- < [0-9]+ >
    %whitespace <- [ \t\r\n]*
    num   <- (!']' .)* { error_message "bad number" }
  )");
  ASSERT_TRUE(!!pg);

  std::vector<ErrorReport> reports;
  pg.set_error_reporter([&](const ErrorReport &r) { reports.push_back(r); });
  EXPECT_FALSE(pg.parse("[1] [x] [3] [y] [5]"));

  ASSERT_EQ(2, reports.size());
  EXPECT_EQ("bad number", reports[0].message);
  EXPECT_EQ(6, reports[0].col);
  EXPECT_EQ(14, reports[1].col);
}

TEST(ErrorReporterTest, Label_is_not_carried_over_after_recovery) {
  parser pg(R"(
    START <- ENTRY+
    ENTRY <- '[' NUM^num ']'
    NUM   <- < [0-9]+ >
    %whitespace <- [ \t\r\n]*
    num   <- (!']' .)* { error_message "bad number" }
  )");
  ASSERT_TRUE(!!pg);

  std::vector<ErrorReport> reports;
  pg.set_error_reporter([&](const ErrorReport &r) { reports.push_back(r); });
  std::vector<std::string> rules;
  pg.set_logger([&](size_t, size_t, const std::string &,
                    const std::string &rule) { rules.push_back(rule); });
  EXPECT_FALSE(pg.parse("[x] y"));

  ASSERT_EQ(2, reports.size());
  EXPECT_EQ("num", reports[0].label);
  EXPECT_EQ("", reports[1].label);
  EXPECT_EQ((std::vector<std::string>{"num", ""}), rules);
}

TEST(ErrorReporterTest, Recovered_error_has_its_recovery_label) {
  parser pg(R"(
    S  <- 'a' N^na 'b' ':'^nb 'c' M^nc
    N  <- < [0-9]+ >
    M  <- < [0-9]+ > { error_message "bad M" }
    na <- (!'b' .)*
    nb <- (!'c' .)*
    nc <- .*
  )");
  ASSERT_TRUE(!!pg);

  std::vector<ErrorReport> reports;
  pg.set_error_reporter([&](const ErrorReport &r) { reports.push_back(r); });
  std::vector<std::string> rules;
  pg.set_logger([&](size_t, size_t, const std::string &,
                    const std::string &rule) { rules.push_back(rule); });
  EXPECT_FALSE(pg.parse("axbcy"));

  ASSERT_EQ(3, reports.size());
  ASSERT_EQ(3, rules.size());
  // A syntax error expecting a rule
  EXPECT_EQ("na", reports[0].label);
  EXPECT_EQ("na", rules[0]);
  // A syntax error expecting only literals
  EXPECT_EQ("nb", reports[1].label);
  EXPECT_EQ("nb", rules[1]);
  // The error_message of another rule
  EXPECT_EQ("bad M", reports[2].message);
  EXPECT_EQ("nc", reports[2].label);
  EXPECT_EQ("nc", rules[2]);
}

TEST(ErrorReporterTest, End_of_input_error_has_no_label) {
  parser pg(R"(
    S <- A / 'ab'
    A <- 'a' 'x' { error_message "bad A" }
  )");
  ASSERT_TRUE(!!pg);

  ErrorReport report;
  pg.set_error_reporter([&](const ErrorReport &r) { report = r; });
  EXPECT_FALSE(pg.parse("abc"));

  EXPECT_EQ("expected end of input", report.message);
  EXPECT_EQ("", report.label);
}

TEST(ErrorReporterTest, Named_capture_in_error_message) {
  parser pg(R"(
    Enums <- Enum*
    Enum  <- 'enum' $name<NAME> '{' NAME+^enum_count '}'
    NAME  <- < [A-Za-z_][A-Za-z0-9_]* >
    %whitespace <- [ \t\r\n]*
    enum_count <- '' { error_message "enum '%{name}' must contain at least one member" }
  )");
  ASSERT_TRUE(!!pg);

  std::string msg;
  pg.set_logger([&](size_t, size_t, const std::string &m, const std::string &) {
    msg = m;
  });
  EXPECT_FALSE(pg.parse("enum Color { }"));
  EXPECT_EQ("enum 'Color' must contain at least one member", msg);
}

TEST(ErrorReporterTest, Unknown_capture_resolves_to_empty) {
  parser pg(R"(
    S <- 'a' T
    T <- 'b' { error_message "missing %{nope}b here" }
    %whitespace <- [ ]*
  )");
  ASSERT_TRUE(!!pg);

  std::string msg;
  pg.set_logger([&](size_t, size_t, const std::string &m, const std::string &) {
    msg = m;
  });
  EXPECT_FALSE(pg.parse("a c"));
  EXPECT_EQ("missing b here", msg);
}

// =============================================================================
// Nesting Depth Limit Tests
// =============================================================================

// "1+1+...+1" with n operators.
static std::string chain(size_t n) {
  std::string s = "1";
  for (size_t i = 0; i < n; i++) {
    s += "+1";
  }
  return s;
}

TEST(MaxDepthTest, Parse_fails_past_the_limit) {
  for (auto packrat : {false, true}) {
    for (auto ast : {false, true}) {
      parser pg(R"(
        E <- '(' E ')' / 'x'
      )");
      ASSERT_TRUE(!!pg);
      if (packrat) { pg.enable_packrat_parsing(); }
      if (ast) { pg.enable_ast(true); }
      pg.set_max_depth(3);

      std::vector<std::string> msgs;
      pg.set_logger([&](size_t ln, size_t col, const std::string &m,
                        const std::string &rule) {
        msgs.push_back(std::to_string(ln) + ":" + std::to_string(col) + " " +
                       m + " (" + rule + ")");
      });

      // Three matches of E in progress at once, then four.
      EXPECT_TRUE(pg.parse("((x))"));
      EXPECT_FALSE(pg.parse("(((x)))"));
      ASSERT_EQ(1u, msgs.size());
      EXPECT_EQ("1:4 exceeded the maximum nesting depth of 3 (E)", msgs[0]);
    }
  }
}

TEST(MaxDepthTest, Parse_is_abandoned_not_backtracked) {
  // Failing only the match that went too deep would let the second
  // alternative take the input. The parse stops instead, and no user code
  // runs once it has.
  parser pg(R"(
    S   <- E / ANY
    E   <- '(' E ')' / 'x'
    ANY <- .*
  )");
  ASSERT_TRUE(!!pg);
  pg.set_max_depth(3);

  auto actions = 0;
  auto leaves = 0;
  pg["ANY"] = [&](const SemanticValues &) { actions++; };
  pg["E"].leave = [&](auto &&...) { leaves++; };

  EXPECT_FALSE(pg.parse("((((x))))"));
  EXPECT_EQ(0, actions);
  EXPECT_EQ(0, leaves);
}

// Without a logger as with one, the match Expr makes in the operand of `!`
// is not reused outside it, so the same rules are entered and the limit is
// reached either way.
TEST(MaxDepthTest, Logger_does_not_change_what_a_negation_enters) {
  parser pg(R"(
    Stmt     <- !(Expr '=') ExprStmt / Assign
    ExprStmt <- Expr ';'
    Assign   <- Expr '=' Expr ';'
    Expr     <- Expr '+' Term / Term
    Term     <- '(' Expr ')' / [0-9]+
  )");
  ASSERT_TRUE(!!pg);
  pg.set_max_depth(7);

  EXPECT_FALSE(pg.parse("((1));"));
  pg.set_logger([](size_t, size_t, const std::string &) {});
  EXPECT_FALSE(pg.parse("((1));"));
}

TEST(MaxDepthTest, Limit_is_reported_after_a_recovered_error) {
  // The recovered error is reported at 1:6, past where the limit is hit.
  parser pg(R"(
    START <- STMT*
    STMT  <- 'a' ';' '(((' 'q' / 'a' '!'^x / E
    E     <- '(' E ')' / 'x'
    x     <- (!';' .)* ';'
  )");
  ASSERT_TRUE(!!pg);
  pg.set_max_depth(4);

  std::vector<std::string> msgs;
  pg.set_logger([&](size_t ln, size_t col, const std::string &m) {
    msgs.push_back(std::to_string(ln) + ":" + std::to_string(col) + " " + m);
  });

  EXPECT_FALSE(pg.parse("a;(((x)))"));
  ASSERT_EQ(2u, msgs.size());
  EXPECT_EQ("1:5 exceeded the maximum nesting depth of 4", msgs[1]);
}

TEST(MaxDepthTest, Limit_is_hit_inside_a_precedence) {
  parser pg(R"(
    EXPR <- ATOM (OP ATOM)* {
      precedence
        L +
    }
    ATOM <- '(' EXPR ')' / [0-9]
    OP   <- '+'
  )");
  ASSERT_TRUE(!!pg);
  pg.set_max_depth(8);

  EXPECT_TRUE(pg.parse("1+(2+(3))"));
  EXPECT_FALSE(pg.parse("1+(2+(3+(4+(5))))"));
}

// The right operand of a right-associative operator is parsed by a nested
// call, not a rule match, so a long chain of them nests as deep as a long run
// of brackets and must hit the limit instead of overflowing the stack. A
// left-associative chain is parsed in a loop and nests no deeper as it grows,
// but its AST does.
TEST(MaxDepthTest, Right_operands_of_precedence_count) {
  for (std::string assoc : {"L", "R"}) {
    for (auto packrat : {false, true}) {
      for (auto ast : {false, true}) {
        parser pg("E <- A (OP A)* { precedence " + assoc +
                  " + }\n A <- [0-9]\n OP <- '+'");
        ASSERT_TRUE(!!pg) << assoc;
        if (packrat) { pg.enable_packrat_parsing(); }
        if (ast) { pg.enable_ast(true); }
        pg.set_max_depth(20);
        std::string msg;
        pg.set_logger([&](size_t, size_t, const std::string &m) { msg = m; });

        auto parse = [&](const std::string &s) {
          std::shared_ptr<Ast> tree;
          return ast ? pg.parse(s, tree) : pg.parse(s);
        };

        EXPECT_TRUE(parse(chain(10))) << assoc;
        if (assoc == "L") {
          if (ast) {
            EXPECT_FALSE(parse(chain(100))) << assoc;
            EXPECT_EQ("exceeded the maximum nesting depth of 20", msg);
          } else {
            EXPECT_TRUE(parse(chain(100))) << assoc;
          }
        } else {
          EXPECT_FALSE(parse(chain(100000))) << assoc;
          EXPECT_EQ("exceeded the maximum nesting depth of 20", msg) << assoc;
        }
      }
    }
  }
}

// A tree that nests deeper than its parse did is held to the limit too, and
// reported at its first node past it, as the parse reports the rule match
// that goes past it.
TEST(MaxDepthTest, Returned_ast_is_held_to_the_limit) {
  for (auto grammar :
       {"E <- A (OP A)* { precedence L + }", "E <- E OP A / A"}) {
    for (auto opt : {false, true}) {
      parser pg(std::string(grammar) +
                "\n A <- < [0-9] >\n OP <- '+'\n %whitespace <- [ \\n]*");
      ASSERT_TRUE(!!pg) << grammar;
      pg.enable_ast(opt);
      pg.set_max_depth(20);
      std::string msg, label;
      pg.set_logger([&](size_t ln, size_t col, const std::string &m,
                        const std::string &rule) {
        msg = std::to_string(ln) + ":" + std::to_string(col) + " " + m;
        label = rule;
      });

      std::shared_ptr<Ast> ast;
      EXPECT_TRUE(pg.parse(chain(18), ast)) << grammar;
      EXPECT_FALSE(pg.parse("\n  " + chain(30), ast)) << grammar;
      EXPECT_EQ("2:3 exceeded the maximum nesting depth of 20", msg);
      EXPECT_EQ("E", label);
      EXPECT_FALSE(ast);
    }
  }
}

// Packrat parsing reuses a subtree built at a shallower depth, which must not
// get past the limit a parse without it stops at.
TEST(MaxDepthTest, Packrat_reuse_is_held_to_the_limit) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S  <- &E W1 / E
      W1 <- W2 'x'?
      W2 <- W3 'x'?
      W3 <- E 'x'?
      E  <- '(' E ')' / N
      N  <- < 'n' >
    )");
    ASSERT_TRUE(!!pg);
    pg.enable_ast();
    if (packrat) { pg.enable_packrat_parsing(); }
    pg.set_max_depth(13);
    std::string msg;
    pg.set_logger([&](size_t ln, size_t col, const std::string &m) {
      msg = std::to_string(ln) + ":" + std::to_string(col) + " " + m;
    });

    std::shared_ptr<Ast> ast;
    EXPECT_FALSE(pg.parse("((((((((n))))))))", ast)) << packrat;
    EXPECT_EQ("1:9 exceeded the maximum nesting depth of 13", msg) << packrat;
  }
}

// A user action can return a tree from another parse, whose positions are not
// in this input.
TEST(MaxDepthTest, Ast_from_another_parse_is_reported_within_the_input) {
  const char *grammar = R"(
    S    <- INC / E
    INC  <- 'include'
    E    <- '(' E ')' / N
    N    <- < 'n' >
    %whitespace <- [ ]*
  )";
  for (auto packrat : {false, true}) {
    parser inner(grammar);
    ASSERT_TRUE(!!inner);
    inner.enable_ast();
    parser outer(grammar);
    ASSERT_TRUE(!!outer);
    outer["INC"] = [&](const SemanticValues &) {
      std::shared_ptr<Ast> ast;
      inner.parse(std::string(100, ' ') + "((((n))))", ast);
      return ast;
    };
    if (packrat) { outer.enable_packrat_parsing(); }
    outer.enable_ast();
    outer.set_max_depth(3);
    std::string msg;
    outer.set_logger([&](size_t ln, size_t col, const std::string &m) {
      msg = std::to_string(ln) + ":" + std::to_string(col) + " " + m;
    });

    std::shared_ptr<Ast> ast;
    EXPECT_FALSE(outer.parse("include", ast)) << "packrat=" << packrat;
    EXPECT_EQ("1:8 exceeded the maximum nesting depth of 3", msg)
        << "packrat=" << packrat;
  }
}

// =============================================================================
// Error Position Tests
// =============================================================================

TEST(ErrorPositionTest, Deeper_error_past_match_wins) {
  // When a nested attempt fails past the accepted match, that deeper error
  // (with its position) is reported instead of end-of-input.
  parser pg(R"(
    S <- Line+
    Line <- [a-z]+ '\n'
  )");
  ASSERT_TRUE(!!pg);

  std::vector<std::string> errors;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    errors.push_back(std::to_string(ln) + ":" + std::to_string(col) + ": " +
                     msg);
  });

  EXPECT_TRUE(pg.parse("ab\ncd\n"));

  errors.clear();
  EXPECT_FALSE(pg.parse("ab\nde"));
  ASSERT_FALSE(errors.empty());
  EXPECT_EQ("2:3: syntax error, expecting <Line>, '\n'.", errors[0]);
}

TEST(ErrorPositionTest, Not_predicate_failure_names_rule) {
  // A leading negative lookahead that fails reports the unexpected token and
  // the expected rule.
  parser pg(R"(S <- !'x' [a-z] 'y')");
  ASSERT_TRUE(!!pg);

  std::vector<std::string> errors;
  pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
    errors.push_back(std::to_string(ln) + ":" + std::to_string(col) + ": " +
                     msg);
  });

  EXPECT_TRUE(pg.parse("ay"));

  errors.clear();
  EXPECT_FALSE(pg.parse("xy"));
  ASSERT_FALSE(errors.empty());
  EXPECT_EQ("1:1: syntax error, unexpected 'xy', expecting <S>.", errors[0]);
}

// =============================================================================
// Enter/Leave Handler Tests

// A recovery expression is parsed with the user data of the parse, as the rest
// of the grammar is.
TEST(RecoveryTest, Recovery_expression_gets_the_user_data) {
  parser pg(R"(
    S    <- (A ';'^skip)*
    A    <- 'a'
    skip <- SKIP
    SKIP <- (!';' .)* ';'?
  )");
  ASSERT_TRUE(!!pg);
  pg["SKIP"] = [](const SemanticValues &, std::any &dt) {
    (*std::any_cast<int *>(dt))++;
  };
  int skipped = 0;
  std::any dt = &skipped;
  EXPECT_FALSE(pg.parse("a;ab;a;", dt));
  EXPECT_EQ(1, skipped);
}

TEST(ErrorTest, Placeholders_at_control_characters_and_end_of_input) {
  parser pg(R"peg(
    S            <- 'a' 'b'^err
    err          <- '' { error_message "unexpected '%c' (token '%t')" }
    %whitespace  <- [ ]*
  )peg");
  std::string message;
  pg.set_logger([&](size_t, size_t, const std::string &msg) { message = msg; });

  EXPECT_FALSE(pg.parse("a\t"));
  EXPECT_EQ(R"e(unexpected '\t' (token '\t'))e", message);
  EXPECT_FALSE(pg.parse("a"));
  EXPECT_EQ("unexpected '' (token '')", message);
}

TEST(ErrorTest, Captured_text_is_not_read_as_a_placeholder) {
  parser pg(R"peg(
    S <- $name<'%t'> 'b'^err
    err <- '' { error_message "%{name}, not %t (100%, %{open)" }
  )peg");
  std::string message;
  pg.set_logger([&](size_t, size_t, const std::string &msg) { message = msg; });

  EXPECT_FALSE(pg.parse("%tz"));
  EXPECT_EQ("%t, not z (100%, %{open)", message);
}

TEST(ErrorTest, Parse_result_carries_the_message_with_its_placeholders_filled) {
  parser pg(R"peg(
    S <- 'a' B
    B <- 'b' { error_message "got %c of %t" }
  )peg");
  auto r = pg["S"].parse(
      "axy", size_t{3}, nullptr,
      [](size_t, size_t, const std::string &, const std::string &) {});
  EXPECT_EQ("got x of xy", r.error_info.message);
}
