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
  Definition d;
  d <= seq(lit("a"), lit("b"));
  bool action_called = false;
  d = [&](const SemanticValues &) { action_called = true; };
  bool predicate_called = false;
  d.predicate = [&](const SemanticValues &, const std::any &, std::string &,
                    std::any &) {
    predicate_called = true;
    return true;
  };
  d.s_ = "source";
  d.line_ = {2, 3};
  d.error_message = "custom message";
  d.max_depth = 7;
  d.eoi_check = false;
  d.no_ast_opt = true;
  d.no_whitespace = true;
  d.ast_name = "NODE";
  d.ast_node_name = "NODE";
  d.ast_node_tag = 42;

  Definition m(std::move(d));
  EXPECT_EQ("custom message", m.error_message);
  EXPECT_EQ(7u, m.max_depth);
  EXPECT_FALSE(m.eoi_check);
  EXPECT_TRUE(m.no_ast_opt);
  EXPECT_TRUE(m.no_whitespace);
  EXPECT_EQ("NODE", m.ast_name);
  EXPECT_EQ("NODE", m.ast_node_name);
  EXPECT_EQ(42u, m.ast_node_tag);
  EXPECT_EQ(std::string("source"), m.s_);
  EXPECT_EQ((std::pair<size_t, size_t>{2, 3}), m.line_);
  EXPECT_TRUE(m.action);
  EXPECT_TRUE(m.predicate);
  EXPECT_TRUE(m.parse("abc").ret); // eoi_check is off, so "c" may follow
  EXPECT_TRUE(action_called);
  EXPECT_TRUE(predicate_called);
  EXPECT_FALSE(m.parse("x").ret);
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
