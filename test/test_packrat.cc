#include <gtest/gtest.h>
#include <peglib.h>

using namespace peg;

// =============================================================================
// Packrat Parsing Tests
// =============================================================================

TEST(PackratTest, Packrat_parser_test_with_whitespace) {
  peg::parser parser(R"(
        ROOT         <-  'a'
        %whitespace  <-  SPACE*
        SPACE        <-  ' '
    )");

  parser.enable_packrat_parsing();

  auto ret = parser.parse("a");
  EXPECT_TRUE(ret);
}

TEST(PackratTest, Packrat_parser_test_with_macro) {
  parser parser(R"(
        EXPRESSION       <-  _ LIST(TERM, TERM_OPERATOR)
        TERM             <-  LIST(FACTOR, FACTOR_OPERATOR)
        FACTOR           <-  NUMBER / T('(') EXPRESSION T(')')
        TERM_OPERATOR    <-  T([-+])
        FACTOR_OPERATOR  <-  T([*/])
        NUMBER           <-  T([0-9]+)
		~_               <-  [ \t]*
		LIST(I, D)       <-  I (D I)*
		T(S)             <-  < S > _
	)");

  parser.enable_packrat_parsing();

  auto ret = parser.parse(" 1 + 2 * 3 * (4 - 5 + 6) / 7 - 8 ");
  EXPECT_TRUE(ret);
}

TEST(PackratTest, Packrat_parser_test_with_precedence_expression_parser) {
  peg::parser parser(R"(
    Expression  <- Atom (Operator Atom)* { precedence L + - L * / }
    Atom        <- _? Number _?
    Number      <- [0-9]+
    Operator    <- '+' / '-' / '*' / '/'
    _           <- ' '+
  )");

  bool ret = parser;
  EXPECT_TRUE(ret);

  parser.enable_packrat_parsing();

  ret = parser.parse(" 1 + 2 * 3 ");
  EXPECT_TRUE(ret);
}

// =============================================================================
// Packrat Correctness Tests
// =============================================================================

TEST(PackratTest, Packrat_correctness_same_result) {
  auto grammar = R"(
    S    <- A / B
    A    <- X 'a'
    B    <- X 'b'
    X    <- 'x' 'y'?
  )";

  // Without packrat
  parser pg1(grammar);
  EXPECT_TRUE(pg1);

  // With packrat
  parser pg2(grammar);
  pg2.enable_packrat_parsing();
  EXPECT_TRUE(pg2);

  std::vector<std::string> inputs = {"xa", "xb", "xya", "xyb", "xc", ""};
  for (const auto &input : inputs) {
    EXPECT_EQ(pg1.parse(input.c_str()), pg2.parse(input.c_str()))
        << "Mismatch for input: '" << input << "'";
  }
}

TEST(PackratTest, Packrat_with_semantic_actions) {
  auto grammar = R"(
    EXPR <- TERM (('+' / '-') TERM)*
    TERM <- < [0-9]+ >
  )";

  // Without packrat
  parser pg1(grammar);
  EXPECT_TRUE(pg1);

  // With packrat
  parser pg2(grammar);
  pg2.enable_packrat_parsing();
  EXPECT_TRUE(pg2);

  // Verify parse results match with and without packrat
  std::vector<std::string> inputs = {"1+2-3", "1+2", "5", "1-2+3-4"};
  for (const auto &input : inputs) {
    EXPECT_EQ(pg1.parse(input.c_str()), pg2.parse(input.c_str()))
        << "Mismatch for input: '" << input << "'";
  }
}

TEST(PackratTest, Packrat_cache_with_choice_backtracking) {
  parser pg(R"(
    S <- A B / A C
    A <- 'hello'
    B <- 'world'
    C <- 'there'
    %whitespace <- [ ]*
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  // A is parsed once due to packrat caching, result reused for second attempt
  size_t a_count = 0;
  pg["A"] = [&](const SemanticValues &) {
    a_count++;
    return std::string("hello");
  };

  EXPECT_TRUE(pg.parse("hello there"));
  EXPECT_EQ(1, a_count); // Packrat should cache A's result
}

TEST(PackratTest, Packrat_cache_across_shared_consuming_prefix) {
  parser pg(R"(
    S <- '(' A ',' A ')' / '(' A ',' ')'
    A <- 'a'
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  size_t a_count = 0;
  pg["A"] = [&](const SemanticValues &) {
    a_count++;
    return std::string("a");
  };

  // The first alternative matches A, fails at the second one, and the second
  // alternative queries A again at the same position. The shared `'('` in
  // front of it must not hide that from the packrat filter.
  EXPECT_TRUE(pg.parse("(a,)"));
  EXPECT_EQ(1, a_count);
}

TEST(PackratTest, Packrat_shared_consuming_prefix_is_not_exponential) {
  parser pg(R"(
    S <- '(' S ',' S ')' / '(' S ',' ')' / 'x'
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  // Each level re-parses S from the second alternative, so an unmemoized S
  // costs 2^depth. Completing at all is the assertion.
  std::string input;
  for (auto i = 0; i < 100; i++) {
    input += '(';
  }
  input += 'x';
  for (auto i = 0; i < 100; i++) {
    input += ",)";
  }
  EXPECT_TRUE(pg.parse(input));
}

// `open` and `close` around `middle`, `depth` times over.
static std::string nested(int depth, const std::string &open,
                          const std::string &middle, const std::string &close) {
  std::string s;
  for (auto i = 0; i < depth; i++) {
    s += open;
  }
  s += middle;
  for (auto i = 0; i < depth; i++) {
    s += close;
  }
  return s;
}

// How many times the rules are parsed, a match reused from a memo not counted.
static size_t count_rule_parses(parser &pg, const std::string &input) {
  size_t count = 0;
  for (const auto &[name, rule] : pg.get_grammar()) {
    if (rule.is_macro) { continue; }
    pg[name.c_str()].enter = [&](const Context &, const char *, size_t,
                                 std::any &) { count++; };
  }
  pg.parse(input);
  return count;
}

TEST(PackratTest, Packrat_is_not_exponential_where_recursion_parses_again) {
  // Each grammar parses its recursive rule again at the same position on
  // every level, so with no memo on the recursion the parses double per
  // level. With one, twice the depth takes about twice the parses.
  struct Case {
    const char *name;
    const char *grammar;
    std::string (*input)(int depth);
  };
  const char *through_macro_argument = R"(Top  <- M(S)
                                          M(p) <- p
                                          S    <- B 'x' / B 'y' / 'z'
                                          B    <- '(' S ')')";
  const Case cases[] = {
      {"if and if-else as two rules",
       R"(S      <- IfElse / IfOnly / 'x;'
          IfElse <- 'if(a)' S 'else' S
          IfOnly <- 'if(a)' S)",
       [](int d) { return nested(d, "if(a)", "x;", ""); }},
      {"two rules around the same rule",
       R"(S <- A 'x' / B 'y' / 'z'
          A <- '(' S ')'
          B <- '(' S ')')",
       [](int d) { return nested(d, "(", "z", ")y"); }},
      {"a choice reached only through a macro argument", through_macro_argument,
       [](int d) { return nested(d, "(", "z", ")y"); }},
      {"the same, on input that never closes", through_macro_argument,
       [](int d) { return nested(d, "(", "", ""); }},
      {"the same macro call in two alternatives",
       R"(S    <- M(B) 'x' / M(B) 'y' / 'z'
          M(p) <- p
          B    <- '(' S ')')",
       [](int d) { return nested(d, "(", "z", ")y"); }},
      {"a cycle through macros by two routes",
       R"(S    <- X('a')
          X(p) <- R / R2 / p
          R    <- '[' Y('b') ']'
          R2   <- '{' Y('b') '}'
          Y(q) <- A(q) 'y' / B(q)
          A(q) <- '(' X(q) ')'
          B(q) <- '(' X(q) ')')",
       [](int d) { return nested(d, "{(", "b", ")}"); }},
      {"an option, then the same rule",
       R"(E <- ('(' E ')' 'a')? '(' E ')' / 'x')",
       [](int d) { return nested(d, "(", "x", ")"); }},
      {"a repetition, then the same rule",
       R"(E <- ('(' E ')' 'a')* '(' E ')' / 'x')",
       [](int d) { return nested(d, "(", "x", ")"); }},
      {"a lookahead, then the same rule",
       R"(E <- &('(' E ')') '(' E ')' / 'x')",
       [](int d) { return nested(d, "(", "x", ")"); }},
      {"a failed alternative, then what follows its choice",
       R"(E <- O '(' E ')' / 'x'
          O <- '(' E ')' '!' / '')",
       [](int d) { return nested(d, "(", "x", ")"); }},
      {"a precedence operator that nests",
       R"(S  <- E
          E  <- A (OP A)* { precedence L + - }
          A  <- 'x'
          OP <- '(' OP ')' '+' / '(' OP ')' '-' / < '+' > / < '-' >)",
       [](int d) { return "x" + nested(d, "(", "", ""); }},
      {"if and if-else as two rules, with whitespace",
       R"(S      <- IfElse / IfOnly / 'x' ';'
          IfElse <- 'if' '(' 'a' ')' S 'else' S
          IfOnly <- 'if' '(' 'a' ')' S
          %whitespace <- [ ]*)",
       [](int d) { return nested(d, "if (a) ", "x;", ""); }},
  };

  for (const auto &c : cases) {
    SCOPED_TRACE(c.name);
    parser pg(c.grammar);
    ASSERT_TRUE(pg);
    pg.enable_packrat_parsing();
    auto at_8 = count_rule_parses(pg, c.input(8));
    auto at_16 = count_rule_parses(pg, c.input(16));
    EXPECT_LE(at_16, 3 * at_8);
  }
}

TEST(PackratTest, Packrat_is_not_exponential_on_a_cycle_away_from_the_start) {
  // Built with the combinators, the cycle U -> B1/B2 -> U does not go through
  // the start rule S.
  auto count_parses = [](int depth) {
    Definition S, U, B1, B2;
    S <= seq(U);
    U <= cho(B1, B2, lit("x;"));
    B1 <= seq(lit("if(a)"), U, lit("else"), U);
    B2 <= seq(lit("if(a)"), U);
    size_t count = 0;
    for (auto *rule : {&S, &U, &B1, &B2}) {
      rule->enter = [&](const Context &, const char *, size_t, std::any &) {
        count++;
      };
    }
    S.enablePackratParsing = true;
    auto input = nested(depth, "if(a)", "x;", "");
    EXPECT_TRUE(S.parse(input.c_str()).ret);
    return count;
  };
  EXPECT_LE(count_parses(16), 3 * count_parses(8));
}

TEST(PackratTest, Packrat_rule_below_a_shared_rule_runs_once) {
  parser pg(R"(
    S <- G 'x' / G 'y'
    G <- H
    H <- [0-9]+
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  size_t h_count = 0;
  pg["H"] = [&](const SemanticValues &) {
    h_count++;
    return std::string("h");
  };

  // Both alternatives reach H only through G, so only G needs a cache entry:
  // the second alternative gets G from it and never re-enters H.
  EXPECT_TRUE(pg.parse("123y"));
  EXPECT_EQ(1, h_count);
}

TEST(PackratTest, Packrat_rule_below_a_shared_macro_runs_once) {
  parser pg(R"(
    S    <- M('a') 'x' / M('a') 'y'
    M(p) <- X p
    X    <- [0-9]+
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  size_t x_count = 0;
  pg["X"] = [&](const SemanticValues &) {
    x_count++;
    return std::string("x");
  };

  // Macros are not memoized, so M cannot stand in for X: X itself must stay
  // cached for the second alternative to reuse it.
  EXPECT_TRUE(pg.parse("123ay"));
  EXPECT_EQ(1, x_count);
}

TEST(PackratTest, Packrat_after_another_start_rule_reassigned_ids) {
  parser pg(R"(
    Top  <- (W / Expr) ';' / W '!'
    W    <- 'w'
    Expr <- Expr '+' Num / Num
    Num  <- [0-9]+
    Sub  <- A B C D E Expr
    A <- 'a'
    B <- 'b'
    C <- 'c'
    D <- 'd'
    E <- 'e'
  )");
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("1+2;"));
  EXPECT_TRUE(pg.get_grammar().at("Sub").parse("abcde1+2").ret);
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg.parse("1+2;"));
}

TEST(PackratTest, Packrat_after_another_start_rule_gave_two_rules_one_id) {
  parser pg(R"(
    Top  <- W 'x' / W 'y' / Expr ';'
    W    <- [0-9a-z]+ '!'
    Expr <- Num '+' Num / Num
    Num  <- [0-9]+
    Sub  <- Expr
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  EXPECT_TRUE(pg.parse("1+2;"));

  const auto &g = pg.get_grammar();
  EXPECT_TRUE(g.at("Sub").parse("1+2").ret);

  EXPECT_TRUE(pg.parse("1+2;"));
}

TEST(PackratTest, Packrat_parse_nested_in_an_action_keeps_the_outer_ids) {
  parser pg(R"(
    Top  <- A (W 'x' / W 'y' / Expr ';')
    A    <- 'a'
    W    <- [0-9a-z]+ '!'
    Expr <- Num '+' Num / Num
    Num  <- [0-9]+
    Sub  <- P Expr / Expr
    P    <- 'p'
  )");
  pg.enable_packrat_parsing();
  EXPECT_TRUE(pg);

  const auto &g = pg.get_grammar();
  auto nested_ok = false;
  pg["A"] = [&](const SemanticValues &) {
    nested_ok = g.at("Sub").parse("1+2").ret;
  };

  EXPECT_TRUE(pg.parse("a1+2;"));
  EXPECT_TRUE(nested_ok);
  EXPECT_NE(g.at("Expr").id, g.at("W").id);

  EXPECT_TRUE(g.at("Sub").parse("1+2").ret);
}

// B is tried twice at the start, where it captures 'a'. Memoized, the second
// try would not capture it again after the first try's capture was rolled
// back, and the $o at the end would have nothing to match.
TEST(PackratTest, Packrat_keeps_the_captures_of_a_retried_rule) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S <- B 'x' / B 'y' B
      B <- $o<[a-z]> / '=' $o
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }

    EXPECT_TRUE(pg.parse("ay=a")) << packrat;
    EXPECT_FALSE(pg.parse("ay=b")) << packrat;
  }
}

// Only the rules that capture or read a capture go without a memo, not Num.
TEST(PackratTest, Back_reference_to_a_capture_of_another_rule) {
  parser pg(R"(
    S     <- Open Num ';' / Open Num Close
    Open  <- '<' $tag<[a-z]> '>'
    Close <- '</' $tag '>'
    Num   <- [0-9]+
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  pg["S"].collect_packrat_stats = true;

  EXPECT_TRUE(pg.parse("<b>12</b>"));
  EXPECT_LT(0u, pg["S"].packrat_stats_[pg["Num"].id].hits);
  EXPECT_FALSE(pg.parse("<b>12</i>"));
}

// Ref is tried at the ':' after a different capture each time.
TEST(PackratTest, Back_reference_is_read_again_after_another_capture) {
  parser pg(R"(
    S     <- Short 'b' Tail '!' / Long Tail
    Short <- $c<'a'>
    Long  <- $c<'ab'>
    Tail  <- Ref '?' / Ref
    Ref   <- ':' $c
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();

  EXPECT_TRUE(pg.parse("ab:a!"));
  EXPECT_TRUE(pg.parse("ab:ab"));
  EXPECT_FALSE(pg.parse("ab:a"));
}

// Sig's cut commits the choice around it, in Func and in Stmt: once "fn" is
// read, neither tries another alternative. A memo of Sig would not.
TEST(PackratTest, Packrat_keeps_a_cut_that_commits_the_callers_choice) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      Item  <- Func / Stmt
      Func  <- Sig Block / Sig ';'
      Stmt  <- Sig '=' Name / Name
      Sig   <- 'fn' ↑ Name '(' ')'
      Block <- '{' '}'
      Name  <- < [a-z]+ >
      %whitespace <- [ ]*
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }

    EXPECT_FALSE(pg.parse("fn")) << packrat;
  }
}

// Gives the rules AST actions that count their runs in `runs`. Such an action
// may be skipped where nothing reads its value (see Holder::parse_core), so
// the counts show which matches built a value.
static void count_ast_actions(parser &pg, const std::vector<std::string> &names,
                              std::map<std::string, size_t> &runs) {
  for (const auto &name : names) {
    auto &rule = pg[name.c_str()];
    rule = [&runs, name](const SemanticValues &vs) {
      runs[name]++;
      return std::make_shared<Ast>("", 1, 1, name.c_str(),
                                   vs.transform<std::shared_ptr<Ast>>());
    };
    rule.action.declare_ast_action<std::shared_ptr<Ast>>(false);
  }
}

// With packrat, a match builds no value when no match of its rule is ever
// read: in a lookahead, a token rule or a `~` rule, or below a rule that
// passes up its first value or runs an action only where its own value is
// read. Values that land in a macro or a rule whose callbacks see them are
// read. What %whitespace matches is thrown away.
TEST(PackratTest, Packrat_builds_no_value_nothing_reads) {
  const char *grammar = R"(
    S       <- &LRM(ARG3) &LOOK &LOOK_PASS TOKEN DROP CHECKED PASS M(ARG)
               &SHARED SHARED T('t')
    LOOK    <- 'i'
    LOOK_PASS <- LOOK_UP
    LOOK_UP <- 'i'
    LRM(X)  <- LRM(X) X / X
    ARG3    <- 'i'
    TOKEN   <- < INNER >
    INNER   <- 'i'
    ~DROP   <- BELOW
    BELOW   <- 'b'
    ~CHECKED <- CHECKED_BELOW
    CHECKED_BELOW <- 'c'
    PASS    <- UP
    UP      <- 'u'
    M(X)    <- X BODY
    ARG     <- 'a'
    BODY    <- 'm'
    SHARED  <- 's'
    T(X)    <- < X > TBODY
    TBODY   <- 'n'
    %whitespace <- SPACE*
    SPACE   <- ' '
  )";
  const std::vector<std::string> names{
      "S",       "LOOK",          "TOKEN", "INNER", "DROP", "BELOW",
      "CHECKED", "CHECKED_BELOW", "UP",    "ARG",   "BODY", "SHARED",
      "SPACE",   "LOOK_UP",       "LRM",   "ARG3",  "T",    "TBODY"};

  parser pg(grammar);
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  std::map<std::string, size_t> runs;
  count_ast_actions(pg, names, runs);
  auto reads_its_value = [](const SemanticValues &vs, const std::any &,
                            std::string &) {
    return vs.size() == 1 && vs[0].has_value();
  };
  pg["CHECKED"].predicate = reads_its_value;

  ASSERT_TRUE(pg.parse("i b c u a m s t n"));
  std::set<std::string> ran;
  for (const auto &[name, n] : runs) {
    ran.insert(name);
  }
  EXPECT_EQ(
      (std::set<std::string>{"S", "TOKEN", "CHECKED", "CHECKED_BELOW", "UP",
                             "ARG", "BODY", "SHARED", "LRM", "ARG3", "TBODY"}),
      ran);

  // Callbacks attached since are taken into account: DROP's predicate reads
  // BELOW's value.
  runs.clear();
  pg["DROP"].predicate = reads_its_value;
  ASSERT_TRUE(pg.parse("i b c u a m s t n"));
  EXPECT_EQ(1u, runs["DROP"]);
  EXPECT_EQ(1u, runs["BELOW"]);
  EXPECT_EQ(0u, runs["LOOK"]);
}

// A match builds no value where nothing reads it: in a lookahead, in a
// token rule or below a `~` rule. A tracer sees every scope, so with one
// every value is built.
TEST(PackratTest, Builds_no_value_nothing_reads) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S     <- &LOOK TOKEN DROP KEPT
      LOOK  <- 'i'
      TOKEN <- < INNER >
      INNER <- 'i'
      ~DROP <- BELOW
      BELOW <- 'b'
      KEPT  <- 'k'
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }
    const std::vector<std::string> names{"S",    "LOOK",  "TOKEN", "INNER",
                                         "DROP", "BELOW", "KEPT"};
    std::map<std::string, size_t> runs;
    count_ast_actions(pg, names, runs);
    auto built = [&]() {
      EXPECT_TRUE(pg.parse("ibk"));
      std::set<std::string> built;
      for (const auto &[name, _] : runs) {
        built.insert(name);
      }
      runs.clear();
      return built;
    };

    EXPECT_EQ((std::set<std::string>{"S", "TOKEN", "KEPT"}), built());

    // Callbacks set since are taken into account: DROP's predicate reads
    // BELOW's value.
    pg["DROP"].predicate = [](const SemanticValues &vs, const std::any &,
                              std::string &) {
      return vs.size() == 1 && vs[0].has_value();
    };
    EXPECT_EQ((std::set<std::string>{"S", "TOKEN", "DROP", "BELOW", "KEPT"}),
              built());
    pg["DROP"].predicate = Predicate();
    EXPECT_EQ((std::set<std::string>{"S", "TOKEN", "KEPT"}), built());

    pg.enable_trace(
        [](const Ope &, const char *, size_t, const SemanticValues &,
           const Context &, const std::any &, std::any &) {},
        [](const Ope &, const char *, size_t, const SemanticValues &,
           const Context &, const std::any &, size_t, std::any &) {});
    EXPECT_EQ(std::set<std::string>(names.begin(), names.end()), built());
  }
}

// A User operator given the semantic values sees every scope, so with one
// every value is built, as with a tracer. One that takes the input, with or
// without the user data, is given no values, and the parse builds no more
// than without it.
TEST(PackratTest, Builds_every_value_only_for_a_user_operator_given_values) {
  auto values = [] {
    return usr([](const char *, size_t, SemanticValues &,
                  std::any &) -> size_t { return 0; });
  };
  auto input = [] {
    return usr([](const char *, size_t) -> size_t { return 0; });
  };
  auto input_and_data = [] {
    return usr([](const char *, size_t, std::any &) -> size_t { return 0; });
  };
  const std::vector<std::string> names{"S",    "LOOK",  "TOKEN", "INNER",
                                       "DROP", "BELOW", "KEPT"};
  const std::set<std::string> read{"S", "TOKEN", "KEPT"};
  const std::set<std::string> all(names.begin(), names.end());
  struct Case {
    const char *label;
    std::shared_ptr<Ope> first, second;
    std::set<std::string> expected;
  };
  for (auto packrat : {false, true}) {
    for (const auto &[label, first, second, expected] :
         {Case{"input, input and data", input(), input_and_data(), read},
          Case{"values, input", values(), input(), all},
          Case{"input, values", input(), values(), all}}) {
      parser pg(R"(
        S     <- &LOOK TOKEN DROP KEPT ~FIRST ~SECOND
        LOOK  <- 'i'
        TOKEN <- < INNER >
        INNER <- 'i'
        ~DROP <- BELOW
        BELOW <- 'b'
        KEPT  <- 'k'
      )",
                {{"FIRST", first}, {"SECOND", second}});
      ASSERT_TRUE(!!pg);
      if (packrat) { pg.enable_packrat_parsing(); }
      std::map<std::string, size_t> runs;
      count_ast_actions(pg, names, runs);
      EXPECT_TRUE(pg.parse("ibk"));
      std::set<std::string> built;
      for (const auto &[name, _] : runs) {
        built.insert(name);
      }
      EXPECT_EQ(expected, built) << label << " packrat=" << packrat;
    }
  }
}

// A memoized match is handed to every caller at its position. It builds no
// value when no match of its rule is ever read.
TEST(PackratTest, Packrat_builds_no_value_for_a_memoized_rule_nothing_reads) {
  parser pg(R"(
    S <- &A 'a' 'x' / &A 'a' 'y'
    A <- B
    B <- 'a'
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  pg["S"].collect_packrat_stats = true;
  std::map<std::string, size_t> runs;
  count_ast_actions(pg, {"S", "A", "B"}, runs);

  ASSERT_TRUE(pg.parse("ay"));
  EXPECT_LT(0u, pg["S"].packrat_stats_[pg["A"].id].hits);
  EXPECT_EQ(1u, runs["S"]);
  EXPECT_EQ(0u, runs["A"]);
  EXPECT_EQ(0u, runs["B"]);
}

// B was numbered apart from A and X, so its id is X's and C's tables do not
// index it. What it reads is read all the same: the memoized Z, which C
// itself uses only in a lookahead.
TEST(PackratTest, Packrat_keeps_the_value_that_a_rule_numbered_apart_reads) {
  Definition A, X, G, B, Z, C;
  X <= chr('x');
  A <= seq(X);
  Z <= chr('z');
  B <= seq(Z);
  G <= seq(B);
  ASSERT_TRUE(A.parse("x").ret);
  ASSERT_TRUE(G.parse("z").ret);
  ASSERT_EQ(X.id, B.id);

  Z = [](const SemanticValues &vs) {
    return std::make_shared<Ast>("", 1, 1, "Z",
                                 vs.transform<std::shared_ptr<Ast>>());
  };
  Z.action.declare_ast_action<std::shared_ptr<Ast>>(false);
  auto has_value = false;
  B = [&](const SemanticValues &vs) {
    has_value = vs.size() == 1 && vs[0].has_value();
  };

  C <= seq(npd(A), apd(cho(seq(Z, chr('1')), Z)), B);
  C.enablePackratParsing = true;
  C.collect_packrat_stats = true;
  ASSERT_TRUE(C.parse("z").ret);
  EXPECT_LT(0u, C.packrat_stats_[Z.id].hits);
  EXPECT_TRUE(has_value);
}

// An operator rule of a precedence is built to hand over its token, though
// its value is thrown away, so what its action reads is built too.
TEST(PackratTest, Packrat_keeps_the_values_below_an_ignored_operator_rule) {
  parser pg(R"(
    S    <- EXPR / &OP 'q'
    EXPR <- ATOM (OP ATOM)* { precedence L + }
    ~OP  <- PLUS 'z' / PLUS
    PLUS <- '+'
    ATOM <- [0-9]+
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  pg["S"].collect_packrat_stats = true;
  std::map<std::string, size_t> runs;
  count_ast_actions(pg, {"OP", "PLUS"}, runs);

  ASSERT_TRUE(pg.parse("1+2"));
  EXPECT_LT(0u, pg["S"].packrat_stats_[pg["PLUS"].id].hits);
  EXPECT_EQ(1u, runs["PLUS"]);
}

// A left-recursive macro forms a scope of its own, which holds the values
// of its arguments in a lookahead too.
TEST(PackratTest, Packrat_keeps_the_value_of_a_macro_argument_in_a_lookahead) {
  parser pg(R"(
    S      <- &Sum(Num) &(Num '!' / Num) [0-9+]+
    Sum(x) <- Sum(x) '+' x / x
    Num    <- [0-9]+
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  pg["S"].collect_packrat_stats = true;
  std::map<std::string, size_t> runs;
  count_ast_actions(pg, {"Num"}, runs);
  auto has_values = true;
  pg["Sum"] = [&](const SemanticValues &vs) {
    for (const auto &v : vs) {
      if (!v.has_value()) { has_values = false; }
    }
    return 1;
  };

  ASSERT_TRUE(pg.parse("1+2"));
  EXPECT_LT(0u, pg["S"].packrat_stats_[pg["Num"].id].hits);
  EXPECT_TRUE(has_values);
}

// A match whose value is thrown away leaves no valueless cache entry for a
// later match of the rule at the same position whose value is read. Both
// alternatives start with A, so the selective packrat memoizes it.
TEST(PackratTest,
     Packrat_keeps_the_value_of_a_rule_read_after_a_dropped_match) {
  parser pg(R"(
    S <- ~A 'z' / A 'y'
    A <- B
    B <- 'a'
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  std::map<std::string, size_t> runs;
  count_ast_actions(pg, {"B"}, runs);
  auto has_value = false;
  pg["S"] = [&](const SemanticValues &vs) {
    has_value = vs.size() == 1 && vs[0].has_value();
  };
  ASSERT_TRUE(pg.parse("ay"));
  EXPECT_TRUE(has_value);
}

// A recovery's expression is parsed for nothing to read, as `~e` is, also
// where its label is memoized for its other uses.
TEST(PackratTest, Packrat_builds_no_value_of_a_recovery_with_the_AST) {
  parser pg(R"(
    S <- !L 'a' ~R / !L 'b' ~R
    R <- 'x' 'y'^L
    L <- '#' [a-z]*
  )");
  ASSERT_TRUE(!!pg);
  pg.enable_packrat_parsing();
  pg.enable_ast();

  std::shared_ptr<Ast> ast;
  EXPECT_FALSE(pg.parse("ax#z", ast));
}

// Whether a value is read depends on the start rule. A parse from another
// start rule nested in an action must not change what the enclosing parse
// builds: S2 reads R only in a lookahead, S1 reads its value.
TEST(PackratTest, Packrat_parse_nested_from_another_start_rule_keeps_values) {
  for (auto with_predicate : {false, true}) {
    parser pg(R"(
      S1 <- N R
      S2 <- &R 'r'
      N  <- 'n'
      R  <- T
      T  <- 'r'
    )");
    ASSERT_TRUE(!!pg);
    pg.enable_packrat_parsing();

    const auto &g = pg.get_grammar();
    auto nested_ok = false;
    pg["N"] = [&](const SemanticValues &) {
      nested_ok = g.at("S2").parse("r").ret;
      return 1;
    };
    pg["T"] = [](const SemanticValues &) { return 42; };
    std::vector<int> seen;
    auto see = [&](const SemanticValues &vs) {
      seen.clear();
      for (const auto &v : vs) {
        seen.push_back(v.has_value() ? std::any_cast<int>(v) : -1);
      }
    };
    if (with_predicate) {
      pg["S1"].predicate = [&](const SemanticValues &vs, const std::any &,
                               std::string &) {
        see(vs);
        return true;
      };
    } else {
      pg["S1"] = see;
    }

    EXPECT_TRUE(pg.parse("nr")) << with_predicate;
    EXPECT_TRUE(nested_ok) << with_predicate;
    EXPECT_EQ((std::vector<int>{1, 42}), seen) << with_predicate;
  }
}

// No whitespace is skipped inside a token, a no_whitespace rule or the
// whitespace, so a rule matched there can match differently than at the same
// position elsewhere: NAME inside TYPE, and COMMENT in the whitespace after
// [a]. A memoized match from there must not stand in for one elsewhere.
TEST(PackratTest, Packrat_keeps_matches_that_skip_no_whitespace_apart) {
  struct {
    const char *grammar;
    std::vector<const char *> inputs;
  } cases[] = {
      {R"(
        S    <- DECL / EXPR
        DECL <- TYPE NAME
        TYPE <- < NAME >
        EXPR <- NAME '/' NAME
        NAME <- < [a-z]+ >
        %whitespace <- [ ]*
      )",
       {"x / y", "int x"}},
      {R"(
        S       <- 'a' 'z' / X
        X       <- [a] COMMENT 'q' / [a] COMMENT '/' 'y'
        COMMENT <- '#' 'x'
        %whitespace <- ([ ] / COMMENT)*
      )",
       {"a#x / y", "a z"}},
      {R"(
        S    <- DECL / EXPR
        DECL <- TYPE NAME
        TYPE <- NAME { no_whitespace }
        EXPR <- NAME '/' NAME
        NAME <- < [a-z]+ >
        %whitespace <- [ ]*
      )",
       {"x / y", "int x"}},
  };
  for (const auto &[grammar, inputs] : cases) {
    for (auto packrat : {false, true}) {
      parser pg(grammar);
      ASSERT_TRUE(!!pg);
      if (packrat) { pg.enable_packrat_parsing(); }
      for (auto input : inputs) {
        EXPECT_TRUE(pg.parse(input)) << input << " " << packrat;
      }
    }
  }
}

// R is left recursive only through N's argument, which detection misses, and
// fails inside M(R), which is being parsed at the same position. That failure
// depends on M(R) around it, so packrat parsing stops once it shows; a memo of
// it would fail R '?' as well.
TEST(PackratTest, Packrat_agrees_where_an_instance_is_entered_again) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S    <- M(R) '!' / R '?' / R '#'
      R    <- M(Q) 'y' / M(R) 'z' / 'n'
      Q    <- 'q'
      M(x) <- N(x 'a') / 'm'
      N(y) <- y
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }

    EXPECT_TRUE(pg.parse("mz?")) << packrat;
  }
}

// A rule may match differently where no whitespace is skipped, so a call of
// it in a token or a no_whitespace rule is a call of its own. Each grammar
// parses as the one written out per context without %whitespace, where a
// rule used there has a copy, R_n, that skips none.
TEST(PackratTest, Whitespace_contexts_parse_as_written_out_per_context) {
  struct {
    const char *grammar;
    const char *written_out;
  } cases[] = {
      {R"(S <- Q ';'
          Q <- < Q '.' I / I >
          I <- [a-b]+
          %whitespace <- [ ]*)",
       R"(S0  <- WS S
          S   <- Q ';' WS
          Q   <- < Q_n '.' I / I > WS
          Q_n <- < Q_n '.' I / I >
          I   <- [a-b]+
          WS  <- [ ]*)"},
      {R"(S <- Path ';'
          Path <- Path '.' Name / Name { no_whitespace }
          Name <- [a-b]+
          %whitespace <- [ ]*)",
       R"(S0     <- WS S
          S      <- Path ';' WS
          Path   <- (Path_n '.' Name / Name) WS
          Path_n <- Path_n '.' Name / Name
          Name   <- [a-b]+
          WS     <- [ ]*)"},
  };
  std::vector<std::string> inputs{""};
  for (size_t i = 0; i < inputs.size(); i++) {
    if (inputs[i].size() < 4) {
      for (auto ch : std::string("a. ;")) {
        inputs.push_back(inputs[i] + ch);
      }
    }
  }
  for (const auto &c : cases) {
    parser off(c.grammar), on(c.grammar), ref(c.written_out);
    ASSERT_TRUE(off && on && ref) << c.grammar;
    on.enable_packrat_parsing();

    std::string differs;
    for (const auto &in : inputs) {
      auto expected = ref.parse(in);
      if (off.parse(in) != expected) { differs += "[" + in + "]"; }
      if (on.parse(in) != expected) { differs += "[" + in + " packrat]"; }
    }
    EXPECT_EQ("", differs) << c.grammar;
  }
}

// The whitespace after 'k' tries R first. Its failure there is not noted, so
// it must not stand in for R's failure in T, which is the error.
TEST(PackratTest, Packrat_reports_a_failure_the_whitespace_met_first) {
  for (auto packrat : {false, true}) {
    parser pg(R"(
      S <- 'k' (T / U)
      T <- < R 'y' >
      U <- < R 'z' >
      R <- 'a' 'b'
      %whitespace <- (R / ' ')*
    )");
    ASSERT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }
    std::string error;
    pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
      error = std::to_string(ln) + ":" + std::to_string(col) + " " + msg;
    });

    EXPECT_FALSE(pg.parse("kaq")) << packrat;
    EXPECT_EQ("1:3 syntax error, unexpected 'q', expecting 'b'.", error)
        << packrat;
  }
}

// Reports the errors of parsing `input` with and without packrat parsing,
// one per line.
static std::pair<std::string, std::string>
errors_with_and_without_packrat(const std::string &grammar, const char *input) {
  std::string errors[2];
  for (auto packrat : {false, true}) {
    parser pg(grammar);
    EXPECT_TRUE(!!pg);
    if (packrat) { pg.enable_packrat_parsing(); }
    pg.set_logger([&](size_t ln, size_t col, const std::string &msg) {
      if (!errors[packrat].empty()) { errors[packrat] += '\n'; }
      errors[packrat] +=
          std::to_string(ln) + ":" + std::to_string(col) + " " + msg;
    });
    EXPECT_FALSE(pg.parse(input));
  }
  return {errors[false], errors[true]};
}

// R fails first outside T, then inside it, where the error is named after T.
// Reusing R's memo in T notes what parsing R again there would.
TEST(PackratTest, Reused_memo_notes_its_failures_again) {
  auto [plain, packrat] = errors_with_and_without_packrat(R"(
    S <- R 'x' / T
    T <- < R 'y' >
    R <- 'a' [b]
  )",
                                                          "ac");
  EXPECT_EQ("1:2 syntax error, unexpected 'c', expecting <R>, <T>.", plain);
  EXPECT_EQ(plain, packrat);
}

// Name's parse in the first alternative fails further on than anything
// before it, which drops what was noted until then. The record kept with
// Name's memo starts there, so the second alternative, reusing the memo,
// lists the failure under Word, as trying Name again would.
TEST(PackratTest, Memo_of_a_parse_that_fails_further_on_notes_from_there) {
  auto [plain, packrat] = errors_with_and_without_packrat(R"(
    S    <- 'x' / Word
    Word <- < Name ':' / Name '=' >
    Name <- [a-z]+ [0-9]
  )",
                                                          "ab;");
  EXPECT_EQ("1:3 syntax error, unexpected ';', expecting <Word>.", plain);
  EXPECT_EQ(plain, packrat);
}

// B's failure is inside two token rules, Outer and Inner, and inside the
// memos of A and Inner. Reused, it is listed under the outermost one.
TEST(PackratTest, Reused_memo_is_named_by_the_outermost_token_rule) {
  auto [plain, packrat] = errors_with_and_without_packrat(R"(
    S     <- Outer
    Outer <- < A ';' / A ',' >
    A     <- Inner '.' / Inner '!'
    Inner <- < B 'z' / B 'w' >
    B     <- [a-z]+ [0-9]
  )",
                                                          "ab;");
  EXPECT_EQ("1:3 syntax error, unexpected ';', expecting <Outer>.", plain);
  EXPECT_EQ(plain, packrat);
}

// A recovery reports the error with R's memoized parse still in progress
// inside T; R's failure in it is named after T. The recovery is in R's own
// choice, so that it commits nothing around R, which is memoized.
TEST(PackratTest, Report_in_a_memoized_parse_names_its_token_rule) {
  auto [plain, packrat] = errors_with_and_without_packrat(R"(
    S   <- T 'x' / T 'y'
    T   <- < R 'a' / R 'b' >
    R   <- 'c' ([de]^Lbl / 'f')
    Lbl <- (!'a' .)*
  )",
                                                          "czax");
  EXPECT_EQ("1:2 syntax error, unexpected 'zax', expecting <T>.", plain);
  EXPECT_EQ(plain, packrat);
}

// R's recovery commits the choice around R, in A and in B. A memo of R
// reused in B would not, and the error after the recovery's would go.
TEST(PackratTest, Packrat_keeps_a_recovery_that_commits_the_callers_choice) {
  const char *grammar = R"(
    S    <- A / B
    A    <- R 'x' / 'q'
    B    <- R 'y' / [a-z]+
    R    <- 'k' ';'^semi
    semi <- (!'x' !'y' .)*
  )";
  {
    auto [plain, packrat] = errors_with_and_without_packrat(grammar, "kz");
    EXPECT_EQ("1:2 syntax error, unexpected 'z', expecting ';'.\n"
              "1:3 syntax error, expecting 'x', 'y'.",
              plain);
    EXPECT_EQ(plain, packrat);
  }
  {
    auto [plain, packrat] = errors_with_and_without_packrat(grammar, "kzy");
    EXPECT_EQ("1:2 syntax error, unexpected 'zy', expecting ';'.", plain);
    EXPECT_EQ(plain, packrat);
  }
}

// Labeled tries Stmt first, whose recovery reports the missing ';'. Item
// then tries Stmt again, which runs the recovery there again, or reuses
// Stmt's memo, which does not: either way the recovery reports nothing
// more, so the ':' that Labeled went on to expect is not reported.
TEST(PackratTest, Recovery_reports_once_where_it_runs) {
  auto [plain, packrat] =
      errors_with_and_without_packrat(R"(
    Prog    <- Item*
    Item    <- Labeled / Stmt
    Labeled <- Stmt ':' Stmt
    Stmt    <- 'let' Name '=' Name ';'^semi / 'print' Name ';'^semi
    Name    <- < [a-z]+ >
    semi    <- (!'let' !'print' .)*
    %whitespace <- [ \t]*
  )",
                                      "let a = b x print c;");
  EXPECT_EQ("1:11 syntax error, unexpected 'x', expecting ';'.", plain);
  EXPECT_EQ(plain, packrat);
}

// A's parse fails at one position 300 times over, more than its notes are
// kept without dropping repeats. J's failure among them is no repeat.
TEST(PackratTest, Many_failures_at_one_position_in_a_memoized_parse) {
  std::string grammar = "S <- A 'x' / A 'y'\nA <- 'a' (K '0' / J";
  for (int i = 1; i < 300; i++) {
    grammar += " / K '" + std::to_string(i) + "'";
  }
  grammar += ")\nJ <- 'b' 'd'\nK <- 'b' 'c'";
  auto [plain, packrat] = errors_with_and_without_packrat(grammar, "abq");
  EXPECT_EQ("1:3 syntax error, unexpected 'q', expecting 'c', 'd'.", plain);
  EXPECT_EQ(plain, packrat);
}

// =============================================================================
// Lookahead Predicate Tests
