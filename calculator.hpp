#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <cstdio>
#include <cstdlib>

namespace calc::detail
{

[[noreturn]] inline void unimplemented(const char* file, int line,
                                       const char* function) noexcept
{
    std::fprintf(stderr, "[ TODO ] %s:%d  %s()\n", file, line, function);
    std::fflush(stderr);
    std::_Exit(EXIT_FAILURE);
}

}  // namespace calc::detail

#define CALC_TODO() ::calc::detail::unimplemented(__FILE__, __LINE__, __func__)

namespace calc
{

inline constexpr std::size_t max_line_length = 256;
inline constexpr std::size_t history_limit = 5;
inline constexpr double max_magnitude = 1'000'000'000'000.0;

using Variables = std::array<std::optional<double>, 26>;

enum class TokenKind
{
   Number,
   Variable,
   Ans,
   Abs,
   Sqrt,
   Assign,
   Plus,
   Minus,
   Star,
   Slash,
   Percent,
   Caret,
   LeftParen,
   RightParen,
   End
};

struct Token
{
   TokenKind kind;
   std::size_t column;
   double value = 0.0;
   char name = '\0';
};

enum class ErrorCode
{
   InvalidToken,
   InvalidNumber,
   Syntax,
   DivisionByZero,
   NoAnswer,
   OutOfRange,
   TooLong,
   UndefinedVariable,
   Domain,
   NoFormula
};

struct CalcError
{
   ErrorCode code;
   std::size_t column;
};

struct HistoryEntry
{
   std::string expression;
   double result;
};

struct UserFunction
{
};

using FunctionTable = std::map<std::string, UserFunction>;
using ScalarFunction = std::function<double(double)>;

struct EvaluationContext
{
};

std::string_view trim(std::string_view text);
std::vector<Token> tokenize(std::string_view input);
double apply_binary(const Token& op, double left, double right);

std::string format_number(double value);
std::string format_error(const CalcError& error);

std::vector<Token> tokenize_advanced(std::string_view input);
double apply_builtin(std::string_view name, const std::vector<double>& args,
                     std::size_t column);
std::pair<std::string, UserFunction> parse_definition(std::string_view text,
                                                      std::size_t column);

double bisect(const ScalarFunction& f, double lo, double hi,
              std::size_t column);
double differentiate(const ScalarFunction& f, double point, std::size_t column);
double integrate(const ScalarFunction& f, double lo, double hi, double panels,
                 std::size_t column);

class Parser
{
 public:
    double parse(std::string_view input,
                 std::optional<double> ans = std::nullopt,
                 const Variables& variables = {});

    [[nodiscard]] std::optional<char> target() const noexcept;

 private:
    friend class Calculator;

    [[nodiscard]] const Token& peek() const;
    bool match(TokenKind kind);

    double parse_expression();
    double parse_term();
    double parse_unary();
    double parse_power();
    double parse_primary();

    double parse_postfix();
    double parse_call();
    double invoke(const Token& call, const std::vector<double>& args);

    std::vector<Token> tokens_;
    std::size_t pos_ = 0;
    std::optional<double> ans_;
    Variables variables_{};
    std::optional<char> target_;

    EvaluationContext* context_ = nullptr;
    std::vector<std::string> active_;
};

class Calculator
{
 public:
    double evaluate(std::string_view input);
    void clear() noexcept;

    [[nodiscard]] std::optional<double> answer() const noexcept;
    [[nodiscard]] const std::vector<HistoryEntry>& history() const noexcept;

    std::optional<std::string> process_line(std::string_view line);
    void run(std::istream& input, std::ostream& output);

    void enable_advanced() noexcept;

 private:
    std::optional<std::string> advanced_command(std::string_view line);
    double sample(double x) const;

    std::optional<double> answer_;
    std::vector<HistoryEntry> history_;
    Variables variables_{};
    std::string formula_;

    bool advanced_ = false;
    FunctionTable functions_;
};

}  // namespace calc
