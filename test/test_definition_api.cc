#include <gtest/gtest.h>
#include <peglib.h>

using namespace peg;

// --- Definition::error_message ---

TEST(DefinitionApiTest, Error_message_custom) {
  parser parser(R"(
    ROOT       <- GREETING
    GREETING   <- 'hello' ' ' NAME
    NAME       <- [a-z]+ { error_message "expected a lowercase name" }
  )");
  ASSERT_TRUE(parser);

  std::string error_msg;
  parser.set_logger([&](size_t, size_t, const std::string &msg,
                        const std::string &) { error_msg = msg; });

  EXPECT_FALSE(parser.parse("hello 123"));
  EXPECT_EQ(error_msg, "expected a lowercase name");
}

TEST(DefinitionApiTest, Error_message_via_definition) {
  parser parser(R"(
    ROOT <- 'hi ' NAME
    NAME <- [a-z]+
  )");
  ASSERT_TRUE(parser);

  parser["NAME"].error_message = "name must be lowercase letters";

  std::string error_msg;
  parser.set_logger([&](size_t, size_t, const std::string &msg,
                        const std::string &) { error_msg = msg; });

  EXPECT_FALSE(parser.parse("hi 123"));
  EXPECT_EQ(error_msg, "name must be lowercase letters");
}

// --- Definition::no_ast_opt ---

TEST(DefinitionApiTest, No_ast_opt_preserves_node) {
  // Without no_ast_opt
  {
    parser pg(R"(
      ROOT  <- ITEM+
      ITEM  <- [a-z]+
    )");
    ASSERT_TRUE(pg);
    pg.enable_ast();

    std::shared_ptr<Ast> ast;
    EXPECT_TRUE(pg.parse("hello", ast));
    auto optimized = pg.optimize_ast(ast);

    bool found_item = false;
    std::function<void(const Ast &)> walk = [&](const Ast &node) {
      if (node.name == "ITEM") found_item = true;
      for (auto &child : node.nodes) {
        walk(*child);
      }
    };
    walk(*optimized);
    // May or may not have ITEM depending on optimization
    (void)found_item;

    // With no_ast_opt on ITEM
    parser pg2(R"(
      ROOT  <- ITEM+
      ITEM  <- [a-z]+
    )");
    ASSERT_TRUE(pg2);
    pg2["ITEM"].no_ast_opt = true;
    pg2.enable_ast();

    std::shared_ptr<Ast> ast2;
    EXPECT_TRUE(pg2.parse("hello", ast2));
    auto optimized2 = pg2.optimize_ast(ast2);

    bool found_item2 = false;
    std::function<void(const Ast &)> walk2 = [&](const Ast &node) {
      if (node.name == "ITEM") found_item2 = true;
      for (auto &child : node.nodes) {
        walk2(*child);
      }
    };
    walk2(*optimized2);
    EXPECT_TRUE(found_item2);
  }
}

// --- Definition::disable_action ---

TEST(DefinitionApiTest, Disable_action_skips_semantic_action) {
  parser parser(R"(
    ROOT <- NUMBER
    NUMBER <- [0-9]+
  )");
  ASSERT_TRUE(parser);

  bool action_called = false;
  parser["NUMBER"] = [&](const SemanticValues &) { action_called = true; };

  EXPECT_TRUE(parser.parse("123"));
  EXPECT_TRUE(action_called);

  // Now disable the action
  action_called = false;
  parser["NUMBER"].disable_action = true;
  EXPECT_TRUE(parser.parse("456"));
  EXPECT_FALSE(action_called);
}

// --- set_logger (lambda version without rule parameter) ---

TEST(DefinitionApiTest, Set_logger_simple_lambda) {
  parser parser(R"(
    ROOT <- 'hello'
  )");
  ASSERT_TRUE(parser);

  size_t error_line = 0;
  size_t error_col = 0;
  std::string error_msg;
  parser.set_logger([&](size_t line, size_t col, const std::string &msg) {
    error_line = line;
    error_col = col;
    error_msg = msg;
  });

  EXPECT_FALSE(parser.parse("world"));
  EXPECT_GT(error_line, 0u);
  EXPECT_GT(error_col, 0u);
  EXPECT_FALSE(error_msg.empty());
}

// --- Definition copy and move ---

TEST(DefinitionApiTest, Definition_is_not_copyable) {
  // A copy would share the rule's holder and leave it pointing at whichever
  // of the two went away first.
  static_assert(!std::is_copy_constructible_v<Definition>);
  static_assert(!std::is_copy_assignable_v<Definition>);
  static_assert(std::is_move_constructible_v<Definition>);
}

TEST(DefinitionApiTest, Moved_definition_takes_over_the_rule) {
  std::optional<Definition> a(std::in_place);
  *a <= lit("ab");
  std::shared_ptr<Ope> ref = *a;

  Definition b(std::move(*a));
  a.reset();
  EXPECT_TRUE(b.parse("ab").ret);

  // What referred to the moved-from rule refers to the new one.
  Definition s;
  s <= seq(ref, lit("c"));
  EXPECT_TRUE(s.parse("abc").ret);
  EXPECT_FALSE(s.parse("abd").ret);
}

TEST(DefinitionApiTest, Moved_definition_keeps_its_settings) {
  auto calls = 0;
  std::vector<Definition> rules;
  for (auto i = 0; i < 3; i++) {
    Definition rule;
    rule <= lit("a");
    rule = [&](const SemanticValues &) { calls++; };
    rule.predicate = [](const SemanticValues &vs, const std::any &,
                        std::string &) { return vs.sv() == "a"; };
    rule.eoi_check = false;
    rule.max_depth = 7;
    rule.error_message = "message";
    rules.push_back(std::move(rule));
  }
  for (const auto &rule : rules) {
    EXPECT_TRUE(rule.parse("ab").ret);
    EXPECT_TRUE(rule.predicate);
    EXPECT_EQ(7u, rule.max_depth);
    EXPECT_EQ("message", rule.error_message);
  }
  EXPECT_EQ(3, calls);
}

TEST(DefinitionApiTest, Moved_definition_builds_its_ast_nodes) {
  for (auto collapse : {false, true}) {
    std::vector<Definition> rules;
    {
      Definition word;
      word.name = "WORD";
      word <= tok(oom(cls("a-z")));
      add_ast_action(word, collapse);
      rules.push_back(std::move(word));
    }
    rules.reserve(2);
    {
      Definition list;
      list.name = "LIST";
      list <= seq(rules[0], zom(seq(chr(','), rules[0])));
      add_ast_action(list, collapse);
      rules.push_back(std::move(list));
    }

    std::shared_ptr<Ast> ast;
    ASSERT_TRUE(rules[1].parse_and_get_value("ab,cd", ast).ret);
    EXPECT_EQ("+ LIST\n  - WORD (ab)\n  - WORD (cd)\n", ast_to_s(ast));
    ASSERT_TRUE(rules[1].parse_and_get_value("ab", ast).ret);
    EXPECT_EQ(collapse ? "- LIST[WORD] (ab)\n" : "+ LIST\n  - WORD (ab)\n",
              ast_to_s(ast));
  }
}

TEST(DefinitionApiTest, Moved_definition_folds_by_precedence) {
  Definition num, op, expr;
  num <= tok(cls("0-9"));
  num = [](const SemanticValues &vs) { return vs.token_to_number<int>(); };
  op <= tok(cls("+*"));
  op = [](const SemanticValues &vs) { return vs.token(); };
  expr <= pre(num, op, {{"+", {1, 'L'}}, {"*", {2, 'L'}}}, expr);
  expr.disable_action = true; // the fold calls it

  // Set after the move, so that only the rule moved to has it.
  Definition moved(std::move(expr));
  moved = [](const SemanticValues &vs) {
    auto a = std::any_cast<int>(vs[0]);
    auto b = std::any_cast<int>(vs[2]);
    return std::any_cast<std::string_view>(vs[1]) == "+" ? a + b : a * b;
  };
  auto val = 0;
  EXPECT_TRUE(moved.parse_and_get_value("2+3*4", val).ret);
  EXPECT_EQ(14, val);
}

// --- Action and Predicate copy ---

TEST(DefinitionApiTest, Action_is_copyable) {
  Action a = [](const SemanticValues &) { return 42; };
  Action b(a); // a non-const lvalue
  const Action &ca = a;
  Action c(ca);
  Action d;
  d = a;
  Action e;
  e = std::move(b);
  Action f, g;
  f = g = [](const SemanticValues &) { return 42; }; // chains

  SemanticValues vs;
  std::any dt;
  for (const Action *action : {&a, &c, &d, &e, &f, &g}) {
    ASSERT_TRUE(*action);
    EXPECT_EQ(42, std::any_cast<int>((*action)(vs, dt, std::any())));
  }
}

TEST(DefinitionApiTest, Predicate_is_copyable) {
  Predicate a = [](const SemanticValues &, const std::any &, std::string &) {
    return true;
  };
  Predicate b(a);
  Predicate c;
  c = a;
  Predicate d;
  d = std::move(b);

  SemanticValues vs;
  std::string msg;
  std::any data;
  for (const Predicate *predicate : {&a, &c, &d}) {
    ASSERT_TRUE(*predicate);
    EXPECT_TRUE((*predicate)(vs, std::any(), msg, data));
  }
}
