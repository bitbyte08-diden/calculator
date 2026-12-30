#include "calculator.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <iostream>

// 프로그램 전역으로 자주 사용되는 공통 유틸리티 함수입니다.
namespace util 
{

// 공백 혹은 캐리지 리턴, 탭인지 확인하는 함수입니다.
bool is_gap(const char& c) {
    return c == 32 || c == '\r' || c == '\t';
}

// 영문자, 밑줄, 숫자인지 확인하는 함수입니다.
bool is_string(const char& c) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// 숫자, 소수점인지 확인하는 함수입니다.
bool is_number(const char& c) {
    return (c >= '0' && c <= '9') || c == '.';
}

// 조건 비교용 문자열입니다.
const std::string string_regex = "abcdefghijklmnopqrstuvwxyz0123456789_";
const std::string number_regex = "0123456789.";
const std::string operator_regex = "=+-*/%^()";

} // namespace util

namespace calc
{

std::string_view trim(std::string_view text)
{
    // CALC_TODO();

    // 문자열의 양 끝을 조건에 맞춰 제거합니다.
    while (!text.empty() && util::is_gap(text.front())) text.remove_prefix(1);
    while (!text.empty() && util::is_gap(text.back())) text.remove_suffix(1);

    return text;
}

std::vector<Token> tokenize(std::string_view input)
{
    // CALC_TODO();

    // 필요한 변수를 선언합니다. 토큰이 시작하는 열 번호는 1부터 시작합니다.
    std::vector<Token> tokens;
    std::size_t column = 1;

    // 입력이 256바이트를 초과한다면 예외로 처리합니다. 이때 오류 위치는 256바이트를 초과한 첫 위치입니다.
    if (input.size() > max_line_length)
        throw CalcError{ErrorCode::TooLong, max_line_length + 1};

    while (!input.empty()) {
        // 유효한 문자가 나오는 포지션까지 이동합니다.
        auto value_pos = input.find_first_not_of(" \r\t");

        // 남은 문자들이 모두 공백이라면 순회를 멈춥니다.
        if (value_pos == std::string::npos) break;

        // 유효한 문자가 나오는 포지션만큼 열에 반영합니다.
        column += value_pos;
        input = input.substr(value_pos);
        const auto& first = input.front();

        // 시작하는 문자가 영문자 혹은 밑줄인 경우
        if (util::is_string(first)) {
            // 단어에 포함할 수 없는 문자의 포지션까지 이동합니다.
            // std::string::npos의 경우 항상 unsignd long의 최대값 (-1) 이기에 끝에 도달시 input.size()를 대입합니다.
            auto end_column = std::min(input.find_first_not_of(util::string_regex), input.size());
            auto token_raw = input.substr(0, end_column);
            input = input.substr(end_column);

            // 현재 열 번호를 토큰에 저장합니다.
            // input의 시작은 항상 문자임을 보장하기 때문입니다.
            Token token = {TokenKind::End, column};
            
            // 기본으로 정의된 토큰을 분류합니다. 
            // 만약 단어가 크기가 1인 소문자라면 변수로 분류합니다. 
            // 모두 포함되지 않으면 잘못된 토큰입니다.
            if (token_raw == "ans") 
                token.kind = TokenKind::Ans;
            else if (token_raw == "abs") 
                token.kind = TokenKind::Abs;
            else if (token_raw == "sqrt")
                token.kind = TokenKind::Sqrt;
            else if (token_raw.size() == 1 && token_raw[0] >= 'a' && token_raw[0] <= 'z') {
                token.kind = TokenKind::Variable;
                token.name = token_raw[0];
            } else {
                throw CalcError{ErrorCode::InvalidToken, column};
            }

            // 포함할 수 없는 문자의 포지션만큼 열에 반영합니다.
            column += end_column;

            // 정상적으로 분류되었다면 토큰을 결과에 추가합니다.
            tokens.push_back(token);
            continue;
        }
        // 시작하는 문자가 소수점 혹은 숫자인 경우 
        if (util::is_number(first)) {
            // 숫자에 포함할 수 없는 문자의 포지션까지 이동합니다.
            // std::string::npos의 경우 항상 unsignd long의 최대값 (-1) 이기에 끝에 도달시 input.size()를 대입합니다.
            auto end_column = std::min(input.find_first_not_of(util::number_regex), input.size());
            auto token_raw = input.substr(0, end_column);
            input = input.substr(end_column);

            {
                // 만약 소수점의 개수가 1보다 많다면 잘못된 토큰으로 처리합니다.
                // 이때 dot_count는 잘못된 토큰을 구분하기 위해서만 사용되므로 스코프를 분리합니다.
                auto dot_count = std::count(token_raw.begin(), token_raw.end(), '.');
                if (dot_count > 1)
                    throw CalcError{ErrorCode::InvalidNumber, column};
            }

            // 소수점의 포지션을 찾습니다. 소수점이 존재하지 않으면 token_raw.size()를 대입합니다.
            // 소수점의 포지션이 token_raw.size()에 두는 이유는 소수점이 없는 경우 결국은 왼쪽 값 ( 소수점 기준 ) 이기 때문입니다.
            auto dot_pos = std::min(token_raw.find_first_of('.'), token_raw.size());

            // 만약 소수점 단일로 들어온 경우, 잘못된 토큰으로 처리합니다.
            if (token_raw.size() == 1 && dot_pos == 0)
                throw CalcError{ErrorCode::InvalidNumber, column};
            
            // 현재 열 번호를 토큰에 저장합니다.
            // input의 시작은 항상 문자임을 보장하기 때문입니다.
            Token token = {TokenKind::Number, column};

            // 왼쪽 값을 double형으로 변환합니다.
            for (std::size_t i = 0; i < dot_pos; i++) {
                token.value *= 10;
                token.value += token_raw[i] - '0';
            }

            {
                // 오른쪽 값을 임시 변수를 통해 double형으로 변환합니다.
                // 순서를 맞추기 위해 오른쪽에서 왼쪽으로 처리합니다.
                // dot_count와 동일한 스코프 정책을 사용합니다.
                double right_value = 0.0;
                for (std::size_t i = token_raw.size() - 1; i > dot_pos; i--) {
                    right_value *= 1e-1;
                    right_value += token_raw[i] - '0';
                }
                token.value += right_value * 1e-1;
            }

            // 만약 숫자의 절대값이 범위를 벗어난다면 예외로 처리합니다.
            if (std::abs(token.value) > max_magnitude)
                throw CalcError{ErrorCode::OutOfRange, column};

            //포함할 수 없는 문자의 포지션만큼 열에 반영합니다.
            column += end_column;

            // 정상적으로 변환되었다면 토큰을 결과에 추가합니다.            
            tokens.push_back(token);
            continue;
        }
        // 시작하는 문자가 미리 정의된 기호인 경우
        if (std::size_t pos = util::operator_regex.find(first); pos != std::string::npos) {
            // 비교한 문자열은 TokenKind의 기호 순서와 동일하나 시작 오프셋이 다릅니다.
            // TokenKind::Assign만큼 더하여 오차를 보정합니다.
            pos += static_cast<int>(TokenKind::Assign);
            Token token = {static_cast<TokenKind>(pos), column++};
            input.remove_prefix(1);
            
            // 토큰을 결과에 추가합니다.            
            tokens.push_back(token);
            continue;
        }
        // 토큰화 가능한 유형이 아니라면 잘못된 토큰으로 처리합니다.
        throw CalcError{ErrorCode::InvalidToken, column};
    }

    // 토큰화가 끝났다면 End 토큰을 추가합니다. 이때 열 번호는 토큰화에 성공한 column에 토큰화에 실패한 input.size() 입니다.
    tokens.push_back({TokenKind::End, column + input.size()});
    return tokens;
}

double apply_binary(const Token& op, double left, double right)
{
    // CALC_TODO();
    // 왼쪽, 오른쪽 피연산자를 들어온 연산자를 적용하여 반환합니다. 오류 처리는 연산 규칙을 따릅니다.
    switch(op.kind) {
        case TokenKind::Plus:
            if (std::abs(left + right) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return left + right;
        case TokenKind::Minus:
            if (std::abs(left - right) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return left - right;
        case TokenKind::Star:
            if (std::abs(left * right) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return left * right;
        case TokenKind::Slash:
            if (right == 0 || right == -0) throw CalcError{ErrorCode::DivisionByZero, op.column};
            if (std::abs(left / right) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return left / right;
        case TokenKind::Percent:
            if (right == 0 || right == -0) throw CalcError{ErrorCode::DivisionByZero, op.column};
            if (std::abs(std::fmod(left, right)) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return std::fmod(left, right);
        case TokenKind::Caret:
            if (left == 0 && right < 0) throw CalcError{ErrorCode::DivisionByZero, op.column};
            if (left < 0 && std::fmod(right, 1.0) != 0) throw CalcError{ErrorCode::Domain, op.column};
            if (std::pow(left, right) > max_magnitude) throw CalcError{ErrorCode::OutOfRange, op.column};
            return std::pow(left, right);
        default:
            throw CalcError{ErrorCode::Syntax, op.column};
    }
}

double Parser::parse(std::string_view input, std::optional<double> ans, const Variables& variables)
{
    auto find_assign_token = [&](){
        return std::find_if(tokens_.begin() + pos_, tokens_.end(), [&](const Token& t) -> bool { return t.kind == TokenKind::Assign; });
    };
    // CALC_TODO();
    // 들어온 입력을 토큰화 이후 계산하는 parse 함수입니다.
    // 사용되는 변수를 초기화 및 대입합니다.
    pos_ = 0;
    ans_ = ans;
    variables_ = variables;
    target_.reset();
    tokens_ = tokenize(input);
    // 만약 첫 토큰이 변수이고, 그 이후에 바로 대입 연산자가 온다면 이는 대입 수식으로 처리합니다.
    if (auto p = peek(); match(TokenKind::Variable) && match(TokenKind::Assign)) {
        // 먼저 대입 연산자가 유일한 대입인지 확인합니다. 아니라면 예외를 발생시킵니다.
        if (auto pos = find_assign_token(); pos != tokens_.end()) {
            throw CalcError{ErrorCode::Syntax, pos->column};
        }

        // 대입을 위한 parse_expression()을 호출합니다.
        variables_[p.name - 'a'] = parse_expression();

        // 만약 마지막 토큰이 End가 아니라면 문제가 있는 수식으로 판단하고 예외를 발생시킵니다.
        if (auto p = peek(); !match(TokenKind::End))
            throw CalcError{ErrorCode::Syntax, p.column};

        // 오류가 없었다면 target_에 반영 후 결과를 반환합니다.
        target_ = p.name;
        return *variables_[p.name - 'a'];
    }

    // 대입 수식이 아니면서 대입 연산자가 존재하는지 확인합니다. 존재한다면 예외를 발생시킵니다.
    if (auto pos = find_assign_token(); pos != tokens_.end()) {
        throw CalcError{ErrorCode::Syntax, pos->column};
    }

    // 대입 수식이 아니라면 match로 인한 pos_오염을 초기화합니다.
    pos_ = 0;

    // 결과를 임시 변수에 저장합니다.
    auto expression = parse_expression();

    // 만약 마지막 토큰이 End가 아니라면 문제가 있는 수식으로 판단하고 예외를 발생시킵니다.
    if (auto p = peek(); !match(TokenKind::End))
        throw CalcError{ErrorCode::Syntax, p.column};
    
    // 계산 결과를 반환합니다.
    return expression;
}

std::optional<char> Parser::target() const noexcept
{
    // CALC_TODO();
    // Parser의 target_ getter 입니다. optional 타입으로, 데이터가 있는지 검증 후 반환합니다.
    if (target_.has_value()) return *target_;
    return std::nullopt;
}

const Token& Parser::peek() const
{
    // CALC_TODO();
    // 지금 pos_이 가리키는 토큰을 반환합니다.
    return tokens_[pos_];
}

bool Parser::match(TokenKind kind)
{
    // CALC_TODO();
    // 지금 pos_이 가리키는 토큰의 kind를 매칭합니다. 만약 일치하다면 pos_를 다음 토큰으로 이동시킵니다.
    if (tokens_[pos_].kind == kind) return ++pos_;
    // 다르다면 아무런 동작을 수행하지 않습니다.
    return false;
}

double Parser::parse_expression()
{
    // CALC_TODO();
    // 덧셈, 뺄셈을 왼쪽부터 반복하여 처리합니다. 
    // 처음 1회 parse_term() 을 호출 한 이후 등장하는 토큰이 +, - 라면 반복적으로 parse_term()을 호출합니다.
    auto term = parse_term();
    for (auto p = peek(); match(TokenKind::Plus) || match(TokenKind::Minus); p = peek()) {
        term = apply_binary(p, term, parse_term());
    }
    return term;
}

double Parser::parse_term()
{
    // CALC_TODO();
    // 곱셈, 나눗셈, 나머지를 왼쪽부터 반복하여 처리합니다.
    // 처음 1회 parse_unary()를 호출 한 이후 등장하는 토큰이 *, /, % 라면 반복적으로 parse_unary()를 호출합니다.
    auto unary = parse_unary();
    for (auto p = peek(); match(TokenKind::Star) || match(TokenKind::Slash) || match(TokenKind::Percent); p = peek()) {
        unary = apply_binary(p, unary, parse_unary());
    }
    return unary;
}

double Parser::parse_unary()
{
    // CALC_TODO();
    // 단항 부호 +, - 를 처리합니다.
    // 연달아 오는 부호가 있다면 재귀 호출을 통해 처리합니다.
    if (match(TokenKind::Plus)) return parse_unary();
    if (match(TokenKind::Minus)) return -parse_unary();
    // 단항 부호가 없다면 parse_power()를 호출합니다.
    return parse_power();
}

double Parser::parse_power()
{
    // CALC_TODO();
    // 거듭제곱을 오른쪽부터 처리합니다.
    // 처음 1회 parse_primary()를 호출 한 이후 등장하는 토큰이 ^ 라면 parse_unary()를 호출하여 오른쪽 값부터 처리합니다.
    auto primary = parse_primary();
    if (auto p = peek(); match(TokenKind::Caret)) primary = apply_binary(p, primary, parse_unary());
    return primary;
}

double Parser::parse_primary()
{
    // CALC_TODO();
    // 숫자, 변수, ans, 괄호로 묶은 수식, 함수 호출을 처리합니다.
    // 괄호 안 수식은 parse_expression()을 통해 독립적으로 계산합니다.
    // 이 규칙은 함수 안 수식에도 적용됩니다.
    auto p = peek();
    if (match(TokenKind::Number)) return p.value;
    if (match(TokenKind::Variable)) {
        // 변수가 유효한지 확인합니다. 아니라면 예외를 발생시킵니다.
        if (variables_[p.name - 'a'].has_value())
            return *variables_[p.name - 'a'];
        throw CalcError{ErrorCode::UndefinedVariable, p.column};
    }
    if (match(TokenKind::Ans)) {
        // ans_가 유효한 결과를 가지고 있는지 확인합니다. 아니라면 예외를 발생시킵니다.
        if (ans_.has_value())
            return *ans_;
        throw CalcError{ErrorCode::NoAnswer, p.column};
    }
    if (match(TokenKind::LeftParen)) {
        auto expression = parse_expression();
        if (match(TokenKind::RightParen))
            return expression;
    }
    if (match(TokenKind::Abs) || match(TokenKind::Sqrt)) {
        if (match(TokenKind::LeftParen)) {
            auto expression = parse_expression();
            if (match(TokenKind::RightParen)) {
                if(p.kind == TokenKind::Abs) return std::abs(expression);
                else {
                    // sqrt 규칙에 따라 예외를 발생시킵니다.
                    if (expression < 0) throw CalcError{ErrorCode::Domain, p.column};
                    return std::sqrt(expression);
                }
            }
        }
    }
    // 토큰 유형에 없다면 p를 현재 토큰으로 다시 동기화 한 이후 ( 괄호가 하나만 있는 경우 등 ) 예외를 발생시킵니다.
    p = peek();
    throw CalcError{ErrorCode::Syntax, p.column};
}

std::string format_number(double value)
{
    // CALC_TODO();
    // 포멧팅을 위한 스트림을 선언합니다.
    std::ostringstream oss;
    // 요구사양에 맞게 스트림을 설정합니다.
    oss.imbue(std::locale::classic());
    oss << std::defaultfloat << std::setprecision(12);
    // 만약 value가 -0이라면 부호를 제거합니다.
    if (value == -0) value = 0;
    oss << value;
    // 스트림의 데이터를 std::string 형태로 반환합니다.
    return oss.str();
}

std::string format_error(const CalcError& error)
{
    // enum class CalcError와 1:1 매칭이 되는 문자열 배열입니다.
    static constexpr const char* code[] = {
        "INVALID_TOKEN",
        "INVALID_NUMBER",
        "SYNTAX",
        "DIVISION_BY_ZERO",
        "NO_ANSWER",
        "OUT_OF_RANGE",
        "TOO_LONG",
        "UNDEFINED_VARIABLE",
        "DOMAIN",
        "NO_FORMULA"
    };
    // CALC_TODO();

    // 포멧팅을 위한 스트림을 선언합니다.
    std::ostringstream oss;
    // 포멧에 맞는 문자열을 생성합니다. 이때 error.code는 항상 code와 대응합니다.
    oss << "error " << code[static_cast<std::size_t>(error.code)] << " at " << error.column;
    // 스트림에 있는 데이터를 std::string으로 반환합니다.
    return oss.str();
}

double Calculator::evaluate(std::string_view input)
{
    // CALC_TODO();
    // 연산에 사용할 parser를 선언합니다.
    Parser parser;
    // 먼저 parse에 input, 계산기가 가진 정답, 변수를 파라미터로 전달하여 계산합니다. 에러가 발생한다면 그대로 호출자에게 전달합니다.
    answer_ = parser.parse(input, answer_, variables_);
    // 문제가 없었다면 parser가 가진 변숫값을 저장한 후 기록에 추가합니다.
    variables_ = parser.variables_;
    history_.push_back({std::string(trim(input)), *answer_});
    // 이때 기록이 limit보다 크다면 가장 오래된 값을 제거합니다.
    if (history_.size() > history_limit)
        history_.erase(history_.begin());
    // 결과를 반환합니다.
    return *answer_;
}

void Calculator::clear() noexcept
{
    // CALC_TODO();
    // 계산기가 가진 변수들을 초기화합니다.
    history_.clear();
    variables_ = {};
    answer_.reset();
    formula_.clear();
}

std::optional<double> Calculator::answer() const noexcept
{
    // CALC_TODO();
    // answer_가 유효한 값을 가지는지 확인합니다. 유효하다면 그 값을, 아니라면 std::nullopt를 반환합니다.
    if (answer_.has_value()) return *answer_;
    return std::nullopt;
}

const std::vector<HistoryEntry>& Calculator::history() const noexcept
{
    // CALC_TODO();
    // history_를 반환합니다.
    return history_;
}

std::optional<std::string> Calculator::process_line(std::string_view line)
{
    // CALC_TODO();
    // evaluate에서 발생하는 에러를 format_error로 포멧팅 하기 위해 try-catch 문을 사용합니다.
    try {
        // 만약 입력받은 원시 명령어가 최대 크기보다 크다면 벗어난 범위를 기준으로 예외를 발생시킵니다.
        if (line.size() > max_line_length) throw CalcError{ErrorCode::TooLong, max_line_length+1};

        //실제 명령어가 담긴 본문을 trim으로 생성합니다. 이때 결과가 비어있다면 빈 문자열을 반환합니다.
        std::string_view trim_line = trim(line);
        if (trim_line.empty()) return "";

        // 출력을 위한 스트림과 명령어, 파라미터를 담을 변수를 선언합니다.
        std::ostringstream oss;
        std::string command, param;
        {
            // 임시로 사용되는 입력 스트림을 별도의 스코프 안에서 선언 후 명령어와 파라미터를 분리합니다.
            std::istringstream iss{std::string(trim_line)};
            iss >> command;
            std::getline(iss, param, '\0');
        }
        // 이미 있는 명령어라면 정해진 동작을 수행합니다.
        // 파라미터가 없는 명령이라면 파라미터의 여부를 확인합니다. 있다면 넘어갑니다.
        if (trim(param).empty()) {
            if (command == "vars") {
                // 변수 배열을 순회합니다.
                for (std::size_t i = 0; i < 26; i++) {
                    // 값이 만약 있다면 출력 스트림에 추가합니다.
                    if (variables_[i].has_value()) {
                        // 만약 처음 들어오는 값이 아니라면 줄바꿈 문자를 추가합니다.
                        if (!oss.str().empty()) oss << '\n';
                        oss << char('a'+i) << " = " << *variables_[i];
                    }
                }
                // 순회를 거친 이후에도 출력 스트림이 비어있다면 변수의 값이 비어있음을 의미합니다.
                // 이 경우 출력 스트림에 "empty" 를 추가합니다.
                if (oss.str().empty()) oss << "empty";

                // 결과를 반환합니다.
                return oss.str();
            }
            if (command == "eval" && trim(param).empty()) {
                // 만약 formula_ 가 비어있다면 명령을 거부하고 예외를 발생시킵니다. 이때 위치는 원본에서 명령어가 처음 등장하는 위치입니다.
                if (formula_.empty()) throw CalcError{ErrorCode::NoFormula, line.find_first_of(util::string_regex) + 1};

                // 결과를 포멧팅하여 반환합니다. evaluate() 에서 발생하는 예외는 catch문에서 처리합니다.
                return format_number(evaluate(formula_));
            }
            if (command == "history" && trim(param).empty()) {
                // history_ 가 비어있다면 출력 스트림에 "empty" 를 추가합니다.
                if (history_.empty()) oss << "empty";
                else {
                    // 비어있지 않다면 최소 하나의 history가 있다는 것을 알 수 있습니다.
                    // 먼저 첫 기록을 출력 스트림에 추가합니다.
                    oss << 1 << ") " << history_[0].expression << " = " << format_number(history_[0].result);

                    // 이후 기록들은 줄바꿈 이후 추가합니다.
                    for (std::size_t i = 1; i < history_.size(); i++) {
                        oss << '\n' << i+1 << ") " << history_[i].expression << " = " << format_number(history_[i].result);
                    }
                }

                // 결과를 반환합니다.
                return oss.str();
            }
            if (command == "clear" && trim(param).empty()) {
                // clear() 함수를 호출하고 "cleared" 를 반환합니다.
                clear();
                return "cleared";
            }
            if (command == "quit" && trim(param).empty()) {
                return std::nullopt;
            }
        }
        if (command == "formula") {
            // formula 명령에서 파라미터가 없다면 Syntax 오류입니다. 예외를 발생시킵니다. 이때 위치는 원본의 끝입니다.
            if (trim(param).empty()) throw CalcError{ErrorCode::Syntax, line.size() + 1};

            // 만약 formula 명령의 파라미터에서 대입이 발견된다면 Syntax 오류입니다.
            if (auto pos = param.find_first_of("="); pos != std::string::npos)
                // 예외를 발생시킵니다. 이때 위치는 원본에서 처음 명령어가 나온 위치 + formula 크기 + 대입 연산자의 위치입니다. 여기에는 시작 위치인 1이 보정됩니다.
                throw CalcError{ErrorCode::Syntax, line.find_first_of(util::string_regex) + 8 + pos};
            
            // 앞뒤 공백을 제거한 수식을 formula_ 에 저장합니다. 저장에 성공하였다면 "saved" 를 반환합니다.
            formula_ = trim(param);
            return "saved";
        }
         
        // 아무런 명령에도 속하지 않는다면 evaluate() 에 원본을 넘깁니다. 그 결과를 포멧팅하여 반환합니다.
        // evaluate() 에서 예외가 발생한다면 catch에서 처리합니다.
        return format_number(evaluate(line));
    } catch (const CalcError& e) {
        // 명령을 처리하는 과정과 계산하는 과정에서 발생하는 모든 예외를 포멧팅하여 반환합니다.
        return format_error(e);
    }
}


void Calculator::run(std::istream& input, std::ostream& output)
{
    // CALC_TODO();
    // 입력을 한줄씩 저장하기 위한 버퍼 변수입니다.
    std::string buffer;

    // 남은 입력이 있다면 buffer로 한 줄을 받습니다.
    while (std::getline(input, buffer, '\n')) {
        // 만약 끝 문자가 캐리지 리턴이라면 제거합니다.
        if (buffer.back() == '\r') buffer.pop_back();

        // process_line() 을 호출합니다.
        auto value = process_line(buffer);
        
        // 만약 유효한 값을 받지 못했다면 quit 명령이므로 계산기를 종료합니다.
        if (!value.has_value()) return;

        // 만약 유효한 값 + 공백이 아니라면 출력 스트림에 값을 추가합니다.
        if (*value != "")
            output << *value << '\n';
    }
}

void Calculator::enable_advanced() noexcept
{
    CALC_TODO();
}

std::vector<Token> tokenize_advanced([[maybe_unused]] std::string_view input)
{
    CALC_TODO();
}

double apply_builtin([[maybe_unused]] std::string_view name,
                     [[maybe_unused]] const std::vector<double>& args,
                     [[maybe_unused]] std::size_t column)
{
    CALC_TODO();
}

double Parser::parse_postfix()
{
    CALC_TODO();
}

double Parser::parse_call()
{
    CALC_TODO();
}

std::pair<std::string, UserFunction> parse_definition(
    [[maybe_unused]] std::string_view text, [[maybe_unused]] std::size_t column)
{
    CALC_TODO();
}

double Parser::invoke([[maybe_unused]] const Token& call,
                      [[maybe_unused]] const std::vector<double>& args)
{
    CALC_TODO();
}

std::optional<std::string> Calculator::advanced_command(
    [[maybe_unused]] std::string_view line)
{
    CALC_TODO();
}

double Calculator::sample([[maybe_unused]] double x) const
{
    CALC_TODO();
}

double bisect([[maybe_unused]] const ScalarFunction& f,
              [[maybe_unused]] double lo, [[maybe_unused]] double hi,
              [[maybe_unused]] std::size_t column)
{
    CALC_TODO();
}

double differentiate([[maybe_unused]] const ScalarFunction& f,
                     [[maybe_unused]] double point,
                     [[maybe_unused]] std::size_t column)
{
    CALC_TODO();
}

double integrate([[maybe_unused]] const ScalarFunction& f,
                 [[maybe_unused]] double lo, [[maybe_unused]] double hi,
                 [[maybe_unused]] double panels,
                 [[maybe_unused]] std::size_t column)
{
    CALC_TODO();
}

}  // namespace calc

// Do not modify the code below. It contains the console entry point and public
// tests.

#include <iostream>

#if !defined(CALCULATOR_TESTS)

int main()
{
    calc::Calculator calculator;

#if defined(CALCULATOR_ADVANCED)
    calculator.enable_advanced();
#endif

    calculator.run(std::cin, std::cout);
}

#else

#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace test
{

struct Case
{
    std::string_view name;
    void (*run)();
};

inline std::vector<Case>& cases()
{
    static std::vector<Case> all;
    return all;
}

struct Register
{
    Register(std::string_view name, void (*run)())
    {
        cases().push_back({ name, run });
    }
};

[[noreturn]] inline void fail(int line, std::string_view reason)
{
    std::cerr << __FILE__ << ':' << line << "  CHECK failed: " << reason
              << '\n';
    std::exit(EXIT_FAILURE);
}

void number(double actual, double expected, int line)
{
    const double tolerance = 1e-12 * std::max(1.0, std::abs(expected));

    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance)
    {
        std::cerr << std::setprecision(17) << "  expected: " << expected
                  << "\n  actual:   " << actual << '\n';
        fail(line, "numeric result mismatch");
    }
}

void text(std::string_view actual, std::string_view expected, int line)
{
    if (actual != expected)
    {
        std::cerr << "  expected (" << expected.size() << " bytes): ["
                  << expected << "]\n  actual   (" << actual.size()
                  << " bytes): [" << actual << "]\n";
        fail(line, "text mismatch");
    }
}

// Keep these tables in enum order so diagnostics work before format_error is
// implemented.
const char* label(calc::ErrorCode e)
{
    static constexpr const char* names[] = { "InvalidToken",
                                             "InvalidNumber",
                                             "Syntax",
                                             "DivisionByZero",
                                             "NoAnswer",
                                             "OutOfRange",
                                             "TooLong",
                                             "UndefinedVariable",
                                             "Domain",
                                             "NoFormula",
                                             "Arity",
                                             "UnknownFunction",
                                             "InvalidDefinition",
                                             "RecursiveCall",
                                             "CallLimit",
                                             "NoBracket",
                                             "NoConvergence" };

    const auto i = static_cast<std::size_t>(e);
    return i < sizeof(names) / sizeof(names[0]) ? names[i] : "UnknownError";
}

const char* label(calc::TokenKind k)
{
    static constexpr const char* names[] = {
        "Number", "Ans",       "Plus",       "Minus", "Star",
        "Slash",  "LeftParen", "RightParen", "End",   "Variable",
        "Assign", "Percent",   "Caret",      "Abs",   "Sqrt",
        "Pi",     "Call",      "Comma",      "Bang"
    };

    const auto i = static_cast<std::size_t>(k);
    return i < sizeof(names) / sizeof(names[0]) ? names[i] : "UnknownToken";
}

template <typename F>
void expect_error(F action, calc::ErrorCode expected, std::size_t column,
                  int line)
{
    try
    {
        action();
    }
    catch (const calc::CalcError& e)
    {
        if (e.code == expected && e.column == column)
        {
            return;
        }

        std::cerr << "  expected: " << label(expected) << " at " << column
                  << "\n  actual:   " << label(e.code) << " at " << e.column
                  << '\n';
        fail(line, "wrong CalcError");
    }

    fail(line, "expected CalcError, but the call returned normally");
}

void tokens(std::string_view input, std::initializer_list<calc::Token> expected,
            int line)
{
    const auto actual = calc::tokenize(input);
    if (actual.size() != expected.size())
    {
        std::cerr << "expected " << expected.size() << " tokens, got "
                  << actual.size() << '\n';
        fail(line, "token count mismatch");
    }

    std::size_t i = 0;
    for (const calc::Token& want : expected)
    {
        const calc::Token& got = actual[i++];

        if (want.kind != got.kind || want.column != got.column)
        {
            std::cerr << "token #" << i << "\n  expected: " << label(want.kind)
                      << " at " << want.column
                      << "\n  actual:   " << label(got.kind) << " at "
                      << got.column << '\n';
            fail(line, "token mismatch");
        }

        if (want.kind == calc::TokenKind::Variable && want.name != got.name)
        {
            std::cerr << "expected variable " << want.name << ", got "
                      << got.name << '\n';
            fail(line, "variable name mismatch");
        }

        if (want.kind == calc::TokenKind::Number)
        {
            number(got.value, want.value, line);
        }
    }
}

void reply(calc::Calculator& c, std::string_view input,
           std::string_view expected, int line)
{
    const auto result = c.process_line(input);
    if (!result)
    {
        fail(line, "unexpected quit");
    }

    text(*result, expected, line);
}

#if defined(CALCULATOR_ADVANCED)

// Allow rounding differences, but require exactly one finite number.
void real_reply(calc::Calculator& c, std::string_view input, double expected,
                double tolerance, int line)
{
    const auto result = c.process_line(input);
    if (!result)
    {
        fail(line, "unexpected quit");
    }

    std::istringstream stream(*result);
    stream.imbue(std::locale::classic());

    double actual = 0;
    if (!(stream >> std::noskipws >> actual) ||
        stream.peek() != std::char_traits<char>::eof() ||
        !std::isfinite(actual) || std::abs(actual - expected) > tolerance)
    {
        std::cerr << "input: " << input
                  << "\nexpected: " << std::setprecision(17) << expected
                  << " +/- " << tolerance << "\nactual: [" << *result << "]\n";
        fail(line, "numeric reply mismatch");
    }
}

#endif  // CALCULATOR_ADVANCED

}  // namespace test

#define TEST_CASE(name)                                        \
    static void name();                                        \
    static const test::Register register_##name(#name, &name); \
    static void name()

#define CHECK(expr)                      \
    do                                   \
    {                                    \
        if (!(expr))                     \
            test::fail(__LINE__, #expr); \
    } while (false)

#define NUMBER(actual, expected) test::number((actual), (expected), __LINE__)

#define TEXT(actual, expected) test::text((actual), (expected), __LINE__)

#define ERROR(expr, code, column)                                              \
    test::expect_error([&] { (void)(expr); }, calc::ErrorCode::code, (column), \
                       __LINE__)

#define TOKENS(input, ...) test::tokens((input), { __VA_ARGS__ }, __LINE__)

#define REPLY(c, line, expected) test::reply((c), (line), (expected), __LINE__)

#if defined(CALCULATOR_ADVANCED)
#define REAL(c, input, expected, tolerance) \
    test::real_reply((c), (input), (expected), (tolerance), __LINE__)
#endif

int main(int argc, char** argv)
{
    if (argc > 2)
    {
        std::cerr << "Usage: calculator_tests [case_name]\n";
        return EXIT_FAILURE;
    }

    int passed = 0;
    for (const auto& item : test::cases())
    {
        if (argc == 2 && item.name != argv[1])
        {
            continue;
        }

        std::cout << "[ RUN  ] " << item.name << std::endl;

        try
        {
            item.run();
        }
        catch (const calc::CalcError& e)
        {
            std::cerr << "Unexpected CalcError: " << test::label(e.code)
                      << " at column " << e.column << '\n';
            return EXIT_FAILURE;
        }
        catch (const std::exception& e)
        {
            std::cerr << "Unexpected exception: " << e.what() << '\n';
            return EXIT_FAILURE;
        }
        catch (...)
        {
            std::cerr << "Unexpected exception type\n";
            return EXIT_FAILURE;
        }

        ++passed;
        std::cout << "[ PASS ] " << item.name << '\n';
    }

    if (passed == 0)
    {
        std::cerr << "No matching test. Check the case name.\n";
        return EXIT_FAILURE;
    }

    std::cout << passed << " test(s) passed.\n";
    return EXIT_SUCCESS;
}

namespace
{

using namespace calc;
using K = TokenKind;

// Step 1 | Whitespace and tokens
TEST_CASE(s1_trim_edges)
{
    const std::string input = " \t 1 +  2 \r";
    const auto view = trim(input);
    TEXT(view, "1 +  2");
    CHECK(view.data() == input.data() + 3);
}

TEST_CASE(s1_trim_empty)
{
    TEXT(trim(""), "");
    TEXT(trim(" \t\r  "), "");
    TEXT(trim("ans"), "ans");
}

TEST_CASE(s1_end_token)
{
    TOKENS("", { K::End, 1 });
    TOKENS(" \t ", { K::End, 4 });
}

TEST_CASE(s1_operator_tokens)
{
    TOKENS("+-*/()", { K::Plus, 1 }, { K::Minus, 2 }, { K::Star, 3 },
           { K::Slash, 4 }, { K::LeftParen, 5 }, { K::RightParen, 6 },
           { K::End, 7 });
}

TEST_CASE(s1_decimals)
{
    TOKENS(".5 + 5. - .0", { K::Number, 1, 0.5 }, { K::Plus, 4 },
           { K::Number, 6, 5.0 }, { K::Minus, 9 }, { K::Number, 11, 0.0 },
           { K::End, 13 });
}

TEST_CASE(s1_original_columns)
{
    TOKENS(" \t12.50 + ans  ", { K::Number, 3, 12.5 }, { K::Plus, 9 },
           { K::Ans, 11 }, { K::End, 16 });
}

TEST_CASE(s1_signs_are_tokens)
{
    TOKENS("-2--.75", { K::Minus, 1 }, { K::Number, 2, 2.0 }, { K::Minus, 3 },
           { K::Minus, 4 }, { K::Number, 5, 0.75 }, { K::End, 8 });
}

TEST_CASE(s1_parenthesized_ans)
{
    TOKENS("(ans/2)", { K::LeftParen, 1 }, { K::Ans, 2 }, { K::Slash, 5 },
           { K::Number, 6, 2.0 }, { K::RightParen, 7 }, { K::End, 8 });
}

TEST_CASE(s1_separate_numbers)
{
    TOKENS("007 8 10.25", { K::Number, 1, 7.0 }, { K::Number, 5, 8.0 },
           { K::Number, 7, 10.25 }, { K::End, 12 });
}

TEST_CASE(s1_line_limit)
{
    TOKENS(std::string(255, ' ') + "1", { K::Number, 256, 1.0 },
           { K::End, 257 });
}

TEST_CASE(s1_variable_and_assign)
{
    TOKENS(" a = x + z", { K::Variable, 2, 0.0, 'a' }, { K::Assign, 4 },
           { K::Variable, 6, 0.0, 'x' }, { K::Plus, 8 },
           { K::Variable, 10, 0.0, 'z' }, { K::End, 11 });
}

TEST_CASE(s1_extended_operators)
{
    TOKENS("abs(-b)%sqrt(9)^2", { K::Abs, 1 }, { K::LeftParen, 4 },
           { K::Minus, 5 }, { K::Variable, 6, 0.0, 'b' }, { K::RightParen, 7 },
           { K::Percent, 8 }, { K::Sqrt, 9 }, { K::LeftParen, 13 },
           { K::Number, 14, 9 }, { K::RightParen, 15 }, { K::Caret, 16 },
           { K::Number, 17, 2 }, { K::End, 18 });
}

// Step 2 | Binary operators
TEST_CASE(s2_add)
{
    NUMBER(apply_binary({ K::Plus, 2 }, 1.25, 2.5), 3.75);
}

TEST_CASE(s2_subtract)
{
    NUMBER(apply_binary({ K::Minus, 4 }, 2, 7), -5);
}

TEST_CASE(s2_multiply)
{
    NUMBER(apply_binary({ K::Star, 1 }, -3, -2.5), 7.5);
}

TEST_CASE(s2_divide)
{
    NUMBER(apply_binary({ K::Slash, 2 }, 7, 2), 3.5);
    NUMBER(apply_binary({ K::Slash, 2 }, 0, -2), 0);
}

TEST_CASE(s2_tiny_divisor)
{
    NUMBER(apply_binary({ K::Slash, 9 }, 2e-15, 1e-15), 2);
}

TEST_CASE(s2_range_boundary)
{
    CHECK(apply_binary({ K::Star, 5 }, -1'000'000, 1'000'000) == -1e12);
    CHECK(apply_binary({ K::Plus, 6 }, 999'999'999'999.0, 1) == 1e12);
}

TEST_CASE(s2_remainder)
{
    NUMBER(apply_binary({ K::Percent, 1 }, 7, 4), 3);
    NUMBER(apply_binary({ K::Percent, 1 }, 11.5, 3), 2.5);
}

TEST_CASE(s2_remainder_sign)
{
    NUMBER(apply_binary({ K::Percent, 2 }, -5.5, 2), -1.5);
    NUMBER(apply_binary({ K::Percent, 2 }, 5.5, -2), 1.5);
}

TEST_CASE(s2_real_power)
{
    NUMBER(apply_binary({ K::Caret, 4 }, 9, 0.5), 3);
    NUMBER(apply_binary({ K::Caret, 4 }, -2, 3), -8);
    NUMBER(apply_binary({ K::Caret, 4 }, 4, -2), 0.0625);
}

TEST_CASE(s2_zero_power)
{
    NUMBER(apply_binary({ K::Caret, 1 }, 0, 0), 1);
    NUMBER(apply_binary({ K::Caret, 1 }, 0, 2), 0);
    NUMBER(apply_binary({ K::Caret, 1 }, -3, 0), 1);
}

// Step 3 | Expressions and assignments
TEST_CASE(s3_literal)
{
    Parser p;

    NUMBER(p.parse("  42.125  "), 42.125);
    NUMBER(p.parse("0000"), 0);
}

TEST_CASE(s3_precedence)
{
    Parser p;

    NUMBER(p.parse("2+3*4"), 14);
    NUMBER(p.parse("20/5+6*3-1"), 21);
}

TEST_CASE(s3_left_associative_add)
{
    Parser p;

    NUMBER(p.parse("10-3-2"), 5);
    NUMBER(p.parse("8-3+2"), 7);
}

TEST_CASE(s3_left_associative_mul)
{
    Parser p;

    NUMBER(p.parse("8/4/2"), 1);
    NUMBER(p.parse("12/3*2"), 8);
}

TEST_CASE(s3_parentheses)
{
    Parser p;

    NUMBER(p.parse("(2+3)*4"), 20);
    NUMBER(p.parse("12/(5-2)"), 4);
}

TEST_CASE(s3_nested)
{
    Parser p;

    NUMBER(p.parse("2*(3+(10-4)/2)"), 12);
    NUMBER(p.parse("(((7)))"), 7);
}

TEST_CASE(s3_leading_sign)
{
    Parser p;

    NUMBER(p.parse("+3"), 3);
    NUMBER(p.parse("-4*3+1"), -11);
}

TEST_CASE(s3_sign_after_operator)
{
    Parser p;

    NUMBER(p.parse("1--2"), 3);
    NUMBER(p.parse("2*-3 + 8/-4"), -8);
}

TEST_CASE(s3_recursive_signs)
{
    Parser p;

    NUMBER(p.parse("-+-+3"), 3);
    NUMBER(p.parse("---2"), -2);
}

TEST_CASE(s3_signed_group)
{
    Parser p;

    NUMBER(p.parse("-(2 + 3) * -(-.5)"), -2.5);
}

TEST_CASE(s3_decimal_arithmetic)
{
    Parser p;

    NUMBER(p.parse(".1 + 0.2"), 0.3);
    NUMBER(p.parse("1. / 4 + .75"), 1);
}

TEST_CASE(s3_whitespace)
{
    Parser p;

    NUMBER(p.parse(" \t-\t( 3 + 4 ) \t / 2\r"), -3.5);
}

TEST_CASE(s3_ans_value)
{
    Parser p;

    NUMBER(p.parse("ans*ans + 2", 3.5), 14.25);
    NUMBER(p.parse("ans+1", 0.0), 1);
}

TEST_CASE(s3_reuse_parser)
{
    Parser p;

    NUMBER(p.parse("ans - 2", 4.0), 2);
    NUMBER(p.parse("5"), 5);
    NUMBER(p.parse("ans", -12.0), -12);
}

TEST_CASE(s3_long_sum)
{
    std::string expression = "1";
    for (int i = 1; i < 128; ++i)
    {
        expression += "+1";
    }
    Parser p;

    NUMBER(p.parse(expression), 128);
}

TEST_CASE(s3_nested_at_limit)
{
    Parser p;
    const std::string expression =
        std::string(127, '(') + "12" + std::string(127, ')');
    NUMBER(p.parse(expression), 12);
}

TEST_CASE(s3_power_right_associative)
{
    Parser p;

    NUMBER(p.parse("2^3^2"), 512);
    NUMBER(p.parse("(2^3)^2"), 64);
}

TEST_CASE(s3_power_and_sign)
{
    Parser p;

    NUMBER(p.parse("-2^2"), -4);
    NUMBER(p.parse("(-2)^2"), 4);
    NUMBER(p.parse("2^-2"), 0.25);
    NUMBER(p.parse("2^-2^2"), 0.0625);
}

TEST_CASE(s3_mod_precedence)
{
    Parser p;

    NUMBER(p.parse("18 / 3 % 4 * 5"), 10);
    NUMBER(p.parse("3+5%3*4"), 11);
    NUMBER(p.parse("11%2^3"), 3);
}

TEST_CASE(s3_abs)
{
    Parser p;

    NUMBER(p.parse("abs(-2.5) + abs(3-8)"), 7.5);
    NUMBER(p.parse("-abs(-3)^2"), -9);
}

TEST_CASE(s3_sqrt)
{
    Parser p;

    NUMBER(p.parse("sqrt ( 9 + 16 )"), 5);
    NUMBER(p.parse("sqrt(2)^2"), 2);
}

TEST_CASE(s3_nested_functions)
{
    Parser p;

    NUMBER(p.parse("sqrt(abs(-81))"), 9);
    NUMBER(p.parse("abs(-sqrt(4+sqrt(25)))"), 3);
}

TEST_CASE(s3_variables)
{
    Parser p;
    Variables vars{};
    vars['a' - 'a'] = 3.0;
    vars['b' - 'a'] = 4.0;
    vars['c' - 'a'] = 1.0;
    NUMBER(p.parse("sqrt(a^2 + b^2) + c", std::nullopt, vars), 6);
    CHECK(!p.target());
}

TEST_CASE(s3_all_letters)
{
    Parser p;
    Variables vars{};
    for (int i = 0; i < 26; ++i)
    {
        vars[i] = i;
        const std::string name(1, static_cast<char>('a' + i));
        NUMBER(p.parse(name, std::nullopt, vars), i);
    }
}

TEST_CASE(s3_target)
{
    Parser p;

    CHECK(!p.target());
    NUMBER(p.parse(" c = 2 + 3 * 4"), 14);
    CHECK(p.target() == 'c');
    NUMBER(p.parse("17"), 17);
    CHECK(!p.target());
}

TEST_CASE(s3_assignment_uses_old_value)
{
    Parser p;
    Variables vars{};
    vars['x' - 'a'] = 4.0;
    NUMBER(p.parse("x = x + ans", 3, vars), 7);
    CHECK(p.target() == 'x');
    CHECK(vars['x' - 'a'] == 4.0);
}

// Step 4 | Error locations and output formatting
TEST_CASE(s4_invalid_token)
{
    ERROR(tokenize(" 2 @ 3"), InvalidToken, 4);
    ERROR(tokenize("ANS"), InvalidToken, 1);
    ERROR(tokenize("3+ans2"), InvalidToken, 3);
    ERROR(tokenize("1e3"), InvalidToken, 2);
    ERROR(tokenize("_ans"), InvalidToken, 1);
}

TEST_CASE(s4_invalid_number)
{
    ERROR(tokenize("  ."), InvalidNumber, 3);
    ERROR(tokenize("1 + 2.3.4"), InvalidNumber, 5);
    ERROR(tokenize("1.."), InvalidNumber, 1);
}

TEST_CASE(s4_too_long)
{
    ERROR(tokenize(std::string(257, ' ')), TooLong, 257);
    ERROR(tokenize("@" + std::string(256, '0')), TooLong, 257);
}

TEST_CASE(s4_literal_range)
{
    Parser p;

    CHECK(p.parse("1000000000000") == 1e12);
    ERROR(p.parse("  -1000000000001"), OutOfRange, 4);
    ERROR(tokenize(std::string(256, '9')), OutOfRange, 1);
}

TEST_CASE(s4_expected_operand)
{
    Parser p;

    ERROR(p.parse(""), Syntax, 1);
    ERROR(p.parse("  1 +  "), Syntax, 8);
    ERROR(p.parse("3*/4"), Syntax, 3);
    ERROR(p.parse(" - "), Syntax, 4);
    ERROR(apply_binary({ K::End, 7 }, 1, 2), Syntax, 7);
}

TEST_CASE(s4_bad_parentheses)
{
    Parser p;

    ERROR(p.parse("()"), Syntax, 2);
    ERROR(p.parse("(1+2"), Syntax, 5);
    ERROR(p.parse("1 + (2 3)"), Syntax, 8);
    ERROR(p.parse("(4))"), Syntax, 4);
}

TEST_CASE(s4_trailing_tokens)
{
    Parser p;

    ERROR(p.parse("2(3)"), Syntax, 2);
    ERROR(p.parse("1 2"), Syntax, 3);
    ERROR(p.parse("3ans", 8.0), Syntax, 2);
    ERROR(p.parse("(1)(2)"), Syntax, 4);
}

TEST_CASE(s4_division_by_zero)
{
    ERROR(apply_binary({ K::Slash, 11 }, 0, -0.0), DivisionByZero, 11);
    Parser p;

    ERROR(p.parse("\t1/0"), DivisionByZero, 3);
    ERROR(p.parse("1/-0"), DivisionByZero, 2);
    ERROR(p.parse("12 / (3-3)"), DivisionByZero, 4);
}

TEST_CASE(s4_missing_ans)
{
    Parser p;

    NUMBER(p.parse("ans", 2.0), 2);
    ERROR(p.parse("  -ans"), NoAnswer, 4);
    ERROR(p.parse("1+ans"), NoAnswer, 3);
}

TEST_CASE(s4_intermediate_range)
{
    Parser p;

    ERROR(p.parse("1000000000000*2/2"), OutOfRange, 14);
    ERROR(p.parse("-1000000000000-1"), OutOfRange, 15);
    ERROR(p.parse("1 / .0000000000001"), OutOfRange, 3);
    ERROR(apply_binary({ K::Plus, 8 }, 1e12, 1), OutOfRange, 8);
}

TEST_CASE(s4_recover_parser)
{
    Parser p;

    ERROR(p.parse("1+("), Syntax, 4);
    NUMBER(p.parse("3*4"), 12);
    ERROR(p.parse("bad"), InvalidToken, 1);
    NUMBER(p.parse("ans/2", 7.0), 3.5);
}

TEST_CASE(s4_error_order)
{
    Parser p;

    ERROR(p.parse("1/0 + @"), InvalidToken, 7);
    ERROR(p.parse("1/0 +"), DivisionByZero, 2);
    ERROR(p.parse("1+*2 + ."), InvalidNumber, 8);
}

TEST_CASE(s4_number_format)
{
    TEXT(format_number(-0.0), "0");
    TEXT(format_number(12.5), "12.5");
    TEXT(format_number(-2), "-2");
    TEXT(format_number(0.1 + 0.2), "0.3");
    TEXT(format_number(2.0 / 3), "0.666666666667");
    TEXT(format_number(12345678.125), "12345678.125");
}

TEST_CASE(s4_error_format)
{
    TEXT(format_error({ ErrorCode::InvalidToken, 1 }),
         "error INVALID_TOKEN at 1");
    TEXT(format_error({ ErrorCode::InvalidNumber, 2 }),
         "error INVALID_NUMBER at 2");
    TEXT(format_error({ ErrorCode::Syntax, 3 }), "error SYNTAX at 3");
    TEXT(format_error({ ErrorCode::DivisionByZero, 4 }),
         "error DIVISION_BY_ZERO at 4");
    TEXT(format_error({ ErrorCode::NoAnswer, 5 }), "error NO_ANSWER at 5");
    TEXT(format_error({ ErrorCode::OutOfRange, 123 }),
         "error OUT_OF_RANGE at 123");
    TEXT(format_error({ ErrorCode::TooLong, 257 }), "error TOO_LONG at 257");
}

TEST_CASE(s4_undefined_variable)
{
    Parser p;

    ERROR(p.parse("  3 + b"), UndefinedVariable, 7);
    ERROR(p.parse("a = a+1"), UndefinedVariable, 5);
    ERROR(p.parse("2a"), Syntax, 2);
    ERROR(p.parse("xy"), InvalidToken, 1);
    ERROR(p.parse("A=1"), InvalidToken, 1);
}

TEST_CASE(s4_assignment_syntax)
{
    Parser p;

    NUMBER(p.parse("z = 2"), 2);
    ERROR(p.parse("a=b=3"), Syntax, 4);
    CHECK(!p.target());
    ERROR(p.parse("ans=4"), Syntax, 4);
    ERROR(p.parse("2 = 7"), Syntax, 3);
    ERROR(p.parse("(b=4)"), Syntax, 3);
    ERROR(p.parse("x = "), Syntax, 5);
    ERROR(p.parse("x=1/0"), DivisionByZero, 4);
    CHECK(!p.target());
}

TEST_CASE(s4_function_syntax)
{
    Parser p;

    ERROR(p.parse("abs -2"), Syntax, 5);
    ERROR(p.parse("sqrt()"), Syntax, 6);
    ERROR(p.parse("abs(1"), Syntax, 6);
    ERROR(p.parse("sqrt(1,2)"), InvalidToken, 7);
    ERROR(p.parse("sin(0)"), InvalidToken, 1);
}

TEST_CASE(s4_domain)
{
    Parser p;

    ERROR(p.parse("a = sqrt(-1)"), Domain, 5);
    ERROR(p.parse("(-2)^0.5"), Domain, 5);
    ERROR(p.parse("(-8)^(1/3)"), Domain, 5);
    TEXT(format_error({ ErrorCode::Domain, 15 }), "error DOMAIN at 15");
}

TEST_CASE(s4_remainder_and_power_errors)
{
    Parser p;

    ERROR(p.parse("5 % -0"), DivisionByZero, 3);
    ERROR(p.parse("0^-1"), DivisionByZero, 2);
    ERROR(p.parse("10^13"), OutOfRange, 3);
    ERROR(p.parse("x = 10^400"), OutOfRange, 7);
}

TEST_CASE(s4_extended_errors)
{
    TEXT(format_error({ ErrorCode::UndefinedVariable, 3 }),
         "error UNDEFINED_VARIABLE at 3");
    TEXT(format_error({ ErrorCode::NoFormula, 2 }), "error NO_FORMULA at 2");
    Parser p;

    NUMBER(p.parse("z=1"), 1);
    ERROR(p.parse("@"), InvalidToken, 1);
    CHECK(!p.target());
}

// Step 5 | Variables, last answer and history
TEST_CASE(s5_empty_session)
{
    Calculator c;

    CHECK(!c.answer().has_value());
    CHECK(c.history().empty());
    ERROR(c.evaluate("ans"), NoAnswer, 1);
    ERROR(c.evaluate("   "), Syntax, 4);
    CHECK(c.history().empty());
    CHECK(!c.answer().has_value());
}

TEST_CASE(s5_chain_ans)
{
    Calculator c;

    NUMBER(c.evaluate("2-2"), 0);
    CHECK(c.answer().has_value());
    NUMBER(c.evaluate("ans+3"), 3);
    NUMBER(c.evaluate("ans*ans"), 9);
    CHECK(c.answer().has_value());
    NUMBER(*c.answer(), 9);
    CHECK(c.history().size() == 3);
}

TEST_CASE(s5_unrounded_answer)
{
    Calculator c;
    c.evaluate("1/3");
    CHECK(c.answer().has_value());
    CHECK(std::abs(*c.answer() - 1.0 / 3.0) < 1e-15);
    CHECK(c.history().size() == 1);
    CHECK(std::abs(c.history()[0].result - 1.0 / 3.0) < 1e-15);
    CHECK(std::abs(c.evaluate("ans*3") - 1) < 1e-14);
}

TEST_CASE(s5_history_owns_input)
{
    Calculator c;
    std::string line = "\t  12  +  30 \r";
    c.evaluate(line);
    line.assign(line.size(), 'x');
    CHECK(c.history().size() == 1);
    TEXT(c.history()[0].expression, "12  +  30");
    NUMBER(c.history()[0].result, 42);
}

TEST_CASE(s5_last_five)
{
    Calculator c;
    for (int i = 1; i <= 9; ++i)
    {
        c.evaluate(std::to_string(i));
    }
    CHECK(c.history().size() == 5);
    for (std::size_t i = 0; i < 5; ++i)
    {
        TEXT(c.history()[i].expression, std::to_string(i + 5));
        NUMBER(c.history()[i].result, static_cast<double>(i + 5));
    }
}

TEST_CASE(s5_failure_preserves_state)
{
    Calculator c;
    for (int i = 1; i <= 5; ++i)
    {
        c.evaluate(std::to_string(i));
    }
    ERROR(c.evaluate("  7 / 0"), DivisionByZero, 5);
    ERROR(c.evaluate("9+"), Syntax, 3);
    ERROR(c.evaluate("bad"), InvalidToken, 1);
    CHECK(c.answer().has_value());
    NUMBER(*c.answer(), 5);
    CHECK(c.history().size() == 5);
    TEXT(c.history().front().expression, "1");
    TEXT(c.history().back().expression, "5");
    NUMBER(c.evaluate("ans * 2"), 10);
    CHECK(c.history().size() == 5);
    TEXT(c.history().front().expression, "2");
}

TEST_CASE(s5_clear_session)
{
    Calculator c;
    c.evaluate("40+2");
    c.clear();
    c.clear();
    CHECK(!c.answer().has_value());
    CHECK(c.history().empty());
    ERROR(c.evaluate("ans+1"), NoAnswer, 1);
    NUMBER(c.evaluate("1+2"), 3);
}

TEST_CASE(s5_independent_sessions)
{
    Calculator first;
    Calculator second;
    first.evaluate("7");
    ERROR(second.evaluate("ans"), NoAnswer, 1);
    second.evaluate("10");
    NUMBER(first.evaluate("ans+2"), 9);
    first.clear();
    NUMBER(second.evaluate("ans*2"), 20);
    CHECK(second.history().size() == 2);
}

TEST_CASE(s5_variable_lifetime)
{
    Calculator c;

    NUMBER(c.evaluate("a=3"), 3);
    NUMBER(c.evaluate("b=4"), 4);
    NUMBER(c.evaluate("c = sqrt(a^2 + b^2)"), 5);
    NUMBER(c.evaluate("a = a + 9"), 12);
    NUMBER(c.evaluate("c"), 5);
    NUMBER(c.evaluate("c+ans"), 10);
}

TEST_CASE(s5_assignment_rollback)
{
    Calculator c;
    c.evaluate("a = 6");
    c.evaluate("4");
    ERROR(c.evaluate(" a = 1/0"), DivisionByZero, 7);
    ERROR(c.evaluate("a = q + 1"), UndefinedVariable, 5);
    ERROR(c.evaluate("a = 3 4"), Syntax, 7);
    CHECK(c.answer() == 4);
    CHECK(c.history().size() == 2);
    TEXT(c.history().front().expression, "a = 6");
    NUMBER(c.evaluate("a + ans"), 10);
}

TEST_CASE(s5_independent_variables)
{
    Calculator first, second;
    first.evaluate("z=0");
    NUMBER(first.evaluate("z"), 0);
    ERROR(second.evaluate("z"), UndefinedVariable, 1);
    second.evaluate("z=5");
    first.clear();
    ERROR(first.evaluate("z"), UndefinedVariable, 1);
    NUMBER(second.evaluate("z"), 5);
}

TEST_CASE(s5_variables_outlive_history)
{
    Calculator c;
    c.evaluate("p = 1 / 3");
    for (int i = 0; i < 6; ++i)
    {
        c.evaluate("0");
    }
    CHECK(c.history().size() == 5);
    CHECK(std::abs(c.evaluate("p*3") - 1) < 1e-14);
}

// Step 6 | Commands and console I/O
TEST_CASE(s6_empty_and_quit)
{
    Calculator c;

    REPLY(c, "", "");
    REPLY(c, " \t \r", "");
    CHECK(!c.process_line("  quit \t").has_value());
}

TEST_CASE(s6_exact_commands)
{
    Calculator c;

    REPLY(c, "HISTORY", "error INVALID_TOKEN at 1");
    REPLY(c, "  quit now", "error INVALID_TOKEN at 3");
    REPLY(c, "clear+2", "error INVALID_TOKEN at 1");
    REPLY(c, "  history  ", "empty");
}

TEST_CASE(s6_history_display)
{
    Calculator c;

    REPLY(c, "  2  +  3 ", "5");
    REPLY(c, "ans / 2", "2.5");
    REPLY(c, "history", "1) 2  +  3 = 5\n2) ans / 2 = 2.5");
    REPLY(c, "history", "1) 2  +  3 = 5\n2) ans / 2 = 2.5");
    REPLY(c, "ans*4", "10");
}

TEST_CASE(s6_history_renumber)
{
    Calculator c;
    for (int i = 1; i <= 6; ++i)
    {
        REPLY(c, std::to_string(i), std::to_string(i));
    }
    REPLY(c, "history", "1) 2 = 2\n2) 3 = 3\n3) 4 = 4\n4) 5 = 5\n5) 6 = 6");
}

TEST_CASE(s6_clear_command)
{
    Calculator c;

    REPLY(c, "3.5", "3.5");
    REPLY(c, "\tclear ", "cleared");
    REPLY(c, "history", "empty");
    REPLY(c, " ans", "error NO_ANSWER at 2");
    REPLY(c, "clear", "cleared");
}

TEST_CASE(s6_errors_keep_answer)
{
    Calculator c;

    REPLY(c, "1/3", "0.333333333333");
    REPLY(c, " 1.2.3", "error INVALID_NUMBER at 2");
    REPLY(c, "  1 +  ", "error SYNTAX at 8");
    REPLY(c, "1/0", "error DIVISION_BY_ZERO at 2");
    REPLY(c, "1000000000000+1", "error OUT_OF_RANGE at 14");
    REPLY(c, "ans*3", "1");
    REPLY(c, "history", "1) 1/3 = 0.333333333333\n2) ans*3 = 1");
}

TEST_CASE(s6_command_length_limit)
{
    Calculator c;

    REPLY(c, "7", "7");
    REPLY(c, std::string(257, ' '), "error TOO_LONG at 257");
    REPLY(c, std::string(252, ' ') + "clear", "error TOO_LONG at 257");
    REPLY(c, "ans", "7");
}

TEST_CASE(s6_quit_stops_reading)
{
    Calculator c;
    std::istringstream input{ "\n2+3*4\nans/2\nquit\n9+9\n" };
    std::ostringstream output;

    c.run(input, output);
    TEXT(output.str(), "14\n7\n");
    std::string remaining;
    CHECK(std::getline(input, remaining));
    TEXT(remaining, "9+9");
}

TEST_CASE(s6_eof_and_crlf)
{
    Calculator c;
    std::istringstream input{ std::string(255, ' ') + "8\r\n \t\r\nans/4" };
    std::ostringstream output;

    c.run(input, output);
    TEXT(output.str(), "8\n2\n");
}

TEST_CASE(s6_full_session)
{
    Calculator c;
    std::istringstream input{
        "history\n 2 + 3 * 4 \nans / 2\n1 / (3 - "
        "3)\nhistory\nclear\nans\n-0\nquit\n42\n"
    };
    std::ostringstream output;

    c.run(input, output);
    TEXT(output.str(),
         "empty\n14\n7\nerror DIVISION_BY_ZERO at 3\n"
         "1) 2 + 3 * 4 = 14\n2) ans / 2 = 7\ncleared\nerror NO_ANSWER at "
         "1\n0\n");
}

TEST_CASE(s6_vars_sorted)
{
    Calculator c;

    REPLY(c, "vars", "empty");
    REPLY(c, "z=0", "0");
    REPLY(c, "b=-2", "-2");
    REPLY(c, "a=abs(b)", "2");
    REPLY(c, "  vars ", "a = 2\nb = -2\nz = 0");
    CHECK(c.history().size() == 3);
    CHECK(c.answer() == 2);
    REPLY(c, "clear", "cleared");
    REPLY(c, "vars", "empty");
}

TEST_CASE(s6_formula_before_values)
{
    Calculator c;

    REPLY(c, " eval", "error NO_FORMULA at 2");
    REPLY(c, "  formula   a*x^2 + b*x + c  ", "saved");
    REPLY(c, "eval", "error UNDEFINED_VARIABLE at 1");
    CHECK(c.history().empty());
    CHECK(!c.answer());
    REPLY(c, "a=2", "2");
    REPLY(c, "b=-3", "-3");
    REPLY(c, "c=1", "1");
    REPLY(c, "x=4", "4");
    REPLY(c, "eval", "21");
    REPLY(c, "x=5", "5");
    REPLY(c, "eval", "36");
    TEXT(c.history().back().expression, "a*x^2 + b*x + c");
}

TEST_CASE(s6_formula_replace_and_clear)
{
    Calculator c;

    REPLY(c, "a=4", "4");
    REPLY(c, "formula a^2", "saved");
    REPLY(c, "eval", "16");
    REPLY(c, "formula\tsqrt(a) + ans", "saved");
    REPLY(c, "eval", "18");
    REPLY(c, "clear", "cleared");
    REPLY(c, "eval", "error NO_FORMULA at 1");
    REPLY(c, "a", "error UNDEFINED_VARIABLE at 1");
}

TEST_CASE(s6_formula_validation)
{
    Calculator c;

    REPLY(c, "formula 3+4", "saved");
    REPLY(c, "formula ", "error SYNTAX at 9");
    REPLY(c, "formula a=3", "error SYNTAX at 10");
    REPLY(c, "formula1", "error INVALID_TOKEN at 1");
    REPLY(c, "eval", "7");
    REPLY(c, "formula 1 +", "saved");
    REPLY(c, "eval", "error SYNTAX at 4");
    CHECK(c.answer() == 7);
    CHECK(c.history().size() == 1);
}

TEST_CASE(s6_formula_recovers)
{
    Calculator c;

    REPLY(c, "formula sqrt(a) % b", "saved");
    REPLY(c, "a=-4", "-4");
    REPLY(c, "eval", "error DOMAIN at 1");
    REPLY(c, "a=25", "25");
    REPLY(c, "b=0", "0");
    REPLY(c, "eval", "error DIVISION_BY_ZERO at 9");
    CHECK(c.answer() == 0);
    REPLY(c, "b=3", "3");
    REPLY(c, "eval", "2");
}

TEST_CASE(s6_variable_session)
{
    Calculator c;
    std::istringstream input{
        "formula sqrt(a^2 + "
        "b^2)\na=3\nb=4\neval\nc=ans\nb=12\neval\nvars\nhistory\nquit\n"
    };
    std::ostringstream output;

    c.run(input, output);
    TEXT(output.str(),
         "saved\n3\n4\n5\n5\n12\n12.3693168769\na = 3\nb = 12\nc = 5\n"
         "1) b=4 = 4\n2) sqrt(a^2 + b^2) = 5\n3) c=ans = 5\n4) b=12 = 12\n"
         "5) sqrt(a^2 + b^2) = 12.3693168769\n");
}

#if defined(CALCULATOR_ADVANCED)

// Step 7 | Constants, built-in functions and factorials
TEST_CASE(s7_mode_is_local)
{
    Calculator basic, extended;
    extended.enable_advanced();

    REPLY(extended, "sin(0)", "0");
    REPLY(basic, "sin(0)", "error INVALID_TOKEN at 1");
    REPLY(basic, "3!", "error INVALID_TOKEN at 2");
    ERROR(tokenize("pi"), InvalidToken, 1);
    REPLY(extended, "clear", "cleared");
    REPLY(extended, "3!", "6");
}

TEST_CASE(s7_token_columns)
{
    const auto t = tokenize_advanced("  max (pi, a!)");
    CHECK(t.size() == 8);
    CHECK(t[0].kind == K::Call && t[0].column == 3);
    TEXT(t[0].word, "max");
    CHECK(t[1].kind == K::LeftParen && t[1].column == 7);
    CHECK(t[2].kind == K::Pi && t[2].column == 8);
    CHECK(t[3].kind == K::Comma && t[3].column == 10);
    CHECK(t[4].kind == K::Variable && t[4].name == 'a' && t[4].column == 12);
    CHECK(t[5].kind == K::Bang && t[5].column == 13);
    CHECK(t[6].kind == K::RightParen && t[6].column == 14);
    CHECK(t[7].kind == K::End && t[7].column == 15);
}

TEST_CASE(s7_token_names)
{
    const auto t = tokenize_advanced("f + f (3)");
    CHECK(t.size() == 7);
    CHECK(t[0].kind == K::Variable && t[0].name == 'f');
    CHECK(t[2].kind == K::Call && t[2].word == "f");
    ERROR(tokenize_advanced("2+Foo(1)"), InvalidToken, 3);
    ERROR(tokenize_advanced("abc1(2)"), InvalidToken, 1);
    ERROR(tokenize_advanced("abcdefghijklmnopq(2)"), InvalidToken, 1);
    ERROR(tokenize_advanced("sin"), InvalidToken, 1);
}

TEST_CASE(s7_builtin_api)
{
    NUMBER(apply_builtin("log", { 81.0, 3.0 }, 4), 4.0);
    NUMBER(apply_builtin("avg", { 1.5, 4.5 }, 8), 3.0);
    ERROR(apply_builtin("min", {}, 9), Arity, 9);
    ERROR(apply_builtin("ln", { -1 }, 8), Domain, 8);
    ERROR(apply_builtin("other", { 2 }, 6), UnknownFunction, 6);
}

TEST_CASE(s7_radians)
{
    Calculator c;
    c.enable_advanced();

    REAL(c, "pi", std::acos(-1.0), 1e-10);
    REAL(c, "sin(pi/6)", 0.5, 1e-10);
    REAL(c, "cos(pi)", -1.0, 1e-10);
    REAL(c, "sin(.7)^2 + cos(.7)^2", 1.0, 1e-10);
}

TEST_CASE(s7_exponent_and_logarithms)
{
    Calculator c;
    c.enable_advanced();

    REAL(c, "ln(exp(2.5))", 2.5, 1e-10);
    REAL(c, "log(8,2)", 3.0, 1e-10);
    REAL(c, "log(4,.5)", -2.0, 1e-10);
    REAL(c, "exp(-1)", std::exp(-1.0), 1e-10);
}

TEST_CASE(s7_log_domain)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "ln(0)", "error DOMAIN at 1");
    REPLY(c, "1+log(0,2)", "error DOMAIN at 3");
    REPLY(c, " log(3,1)", "error DOMAIN at 2");
    REPLY(c, "log(3,-2)", "error DOMAIN at 1");
}

TEST_CASE(s7_range)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "2+exp(30)", "error OUT_OF_RANGE at 3");
    REPLY(c, "exp(1000)", "error OUT_OF_RANGE at 1");
    REPLY(c, "avg(1000000000000,1000000000000)", "1e+12");
}

TEST_CASE(s7_variadic)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "max(-3,-1,-2,-10)", "-1");
    REPLY(c, "min(7,6,5,4,3,2)", "2");
    REPLY(c, "avg(-2,2,3,4,8)", "3");
    REPLY(c, "avg(9)", "9");
}

TEST_CASE(s7_nested_arguments)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "a=3", "3");
    REPLY(c, "min(9,max(2*a,4),avg(4,3+2,6))", "5");
    REPLY(c, "sqrt(abs(-16)) + max (ans,2^3)", "12");
}

TEST_CASE(s7_argument_counts)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "2 + sin()", "error ARITY at 5");
    REPLY(c, "log(3)", "error ARITY at 1");
    REPLY(c, "abs(1,2)", "error ARITY at 1");
    REPLY(c, "max()", "error ARITY at 1");
    REPLY(c, "avg()", "error ARITY at 1");
}

TEST_CASE(s7_bad_separators)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "min(,2)", "error SYNTAX at 5");
    REPLY(c, "min(1,)", "error SYNTAX at 7");
    REPLY(c, "min(1,,2)", "error SYNTAX at 7");
    REPLY(c, "min(1 2)", "error SYNTAX at 7");
    REPLY(c, "1,2", "error SYNTAX at 2");
}

TEST_CASE(s7_unknown_function)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "1 + foo(2)", "error UNKNOWN_FUNCTION at 5");
    REPLY(c, "a=4", "4");
    REPLY(c, "a(2)", "error UNKNOWN_FUNCTION at 1");
    REPLY(c, "a*(2)", "8");
}

TEST_CASE(s7_factorial_edges)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "0!", "1");
    REPLY(c, "1!", "1");
    REPLY(c, "14!", "87178291200");
    REPLY(c, "15!", "error OUT_OF_RANGE at 3");
}

TEST_CASE(s7_factorial_domain)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "(-1)!", "error DOMAIN at 5");
    REPLY(c, "2.5 !", "error DOMAIN at 5");
    REPLY(c, "3!!", "error SYNTAX at 3");
    REPLY(c, "!3", "error SYNTAX at 1");
    REPLY(c, "(3!)!", "720");
}

TEST_CASE(s7_precedence)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "-3!", "-6");
    REPLY(c, "2^3!", "64");
    REPLY(c, "3!^2", "36");
    REPLY(c, "-2^3!+sqrt(9)!", "-58");
    REPLY(c, "(2+2)!%7", "3");
}

TEST_CASE(s7_failure_is_atomic)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "a=2", "2");
    REPLY(c, "9", "9");
    REPLY(c, "a=max(1,ln(-1))", "error DOMAIN at 9");
    CHECK(c.answer() == 9.0 && c.history().size() == 2);
    REPLY(c, "vars", "a = 2");
}

TEST_CASE(s7_formula_and_assignment)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula max(a!,b^2)", "saved");
    REPLY(c, "a=3", "3");
    REPLY(c, "b=2", "2");
    REPLY(c, "eval", "6");
    REPLY(c, "b=avg(ans,2)", "4");
    REPLY(c, "eval", "16");
}

TEST_CASE(s7_argument_error_order)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "max(1/0,ln(-1))", "error DIVISION_BY_ZERO at 6");
    REPLY(c, "sin(1,1/0)", "error DIVISION_BY_ZERO at 8");
    REPLY(c, "foo(a)", "error UNDEFINED_VARIABLE at 5");
    REPLY(c, "avg(1, a=3)", "error SYNTAX at 9");
}

TEST_CASE(s7_advanced_console)
{
    Calculator c;
    c.enable_advanced();

    std::istringstream input{ "a=3\navg(2,4,a!)\nln(-1)\nans+1\nquit\n9\n" };
    std::ostringstream out;

    c.run(input, out);
    TEXT(out.str(), "3\n4\nerror DOMAIN at 1\n5\n");
}

// Step 8 | User-defined functions and scope
TEST_CASE(s8_one_to_four_parameters)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def sq(t) = t^2", "defined");
    REPLY(c, "def sub(a,b) = a-b", "defined");
    REPLY(c, "def mix(x,y,z) = x*y+z", "defined");
    REPLY(c, "def digits(a,b,c,d) = 1000*a+100*b+10*c+d", "defined");
    REPLY(c, "sq(-3)", "9");
    REPLY(c, "sub(2+3,1)", "4");
    REPLY(c, "mix(sq(2), 3, max(1,5))", "17");
    REPLY(c, "digits(4,3,2,1)", "4321");
    REPLY(c, "vars", "empty");
}

TEST_CASE(s8_call_arity_and_location)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def add(a,b)=a+b", "defined");
    REPLY(c, "add()", "error ARITY at 1");
    REPLY(c, "3 + add(1)", "error ARITY at 5");
    REPLY(c, "add(1,2,3)", "error ARITY at 1");
    REPLY(c, "1 + missing(2)", "error UNKNOWN_FUNCTION at 5");
    CHECK(c.history().empty());
    REPLY(c, "add(1,2)", "3");
}

TEST_CASE(s8_reserved_names)
{
    Calculator c;
    c.enable_advanced();

    for (const auto name :
         { "ans",     "pi",    "abs",   "sqrt",    "sin",      "cos",
           "ln",      "log",   "exp",   "min",     "max",      "avg",
           "def",     "funcs", "vars",  "history", "clear",    "quit",
           "formula", "eval",  "solve", "diff",    "integrate" })
    {
        REPLY(c, std::string("def ") + name + "(t)=t",
              "error INVALID_DEFINITION at 1");
    }
    REPLY(c, "funcs", "empty");
    REPLY(c, "sqrt(9)", "3");
}

TEST_CASE(s8_invalid_parameters)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def f()=1", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(a,b,c,d,e)=a", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(a,b,a)=a", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(ab)=1", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(A)=1", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(a,)=a", "error INVALID_DEFINITION at 1");
    REPLY(c, "funcs", "empty");
}

TEST_CASE(s8_definition_syntax_and_name_length)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "  def (t)=t", "error INVALID_DEFINITION at 3");
    REPLY(c, "def bad2(t)=t", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(t) t", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(t) =  ", "error INVALID_DEFINITION at 1");
    REPLY(c, "def f(t)=a=t", "error INVALID_DEFINITION at 1");
    REPLY(c, "def abcdefghijklmnopq(t)=t", "error INVALID_DEFINITION at 1");
    REPLY(c, "def abcdefghijklmnop(t)=t", "defined");
    REPLY(c, "abcdefghijklmnop(7)", "7");
}

TEST_CASE(s8_sorted_listing_and_redefinition)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "funcs", "empty");
    REPLY(c, "def zoo(t) = t + 1", "defined");
    REPLY(c, "def add( a , b ) =   a  + b  ", "defined");
    REPLY(c, "funcs", "add(a,b) = a  + b\nzoo(t) = t + 1");
    REPLY(c, "def zoo(x,y) = x-y", "defined");
    REPLY(c, "def zoo(x,x) = 0", "error INVALID_DEFINITION at 1");
    REPLY(c, "funcs", "add(a,b) = a  + b\nzoo(x,y) = x-y");
    REPLY(c, "zoo(4)", "error ARITY at 1");
    REPLY(c, "zoo(4,1)", "3");
}

TEST_CASE(s8_deferred_body_evaluation)
{
    Calculator c;
    c.enable_advanced();

    // Each stored body has its own column numbers starting at 1.
    REPLY(c, "def outer(x) = 1 + inner(x)", "defined");
    REPLY(c, "outer(4)", "error UNKNOWN_FUNCTION at 5");
    REPLY(c, "def inner(y) = y +", "defined");
    REPLY(c, "outer(4)", "error SYNTAX at 4");
    CHECK(c.history().empty());
    REPLY(c, "def inner(y) = y^2", "defined");
    REPLY(c, "outer(4)", "17");
}

TEST_CASE(s8_variable_and_function_same_name)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "f=10", "10");
    REPLY(c, "def f(t)=f+t", "defined");
    REPLY(c, "f + f(2)", "22");
    REPLY(c, "f=f(3)", "13");
    REPLY(c, "f(1)", "14");
    REPLY(c, "vars", "f = 13");
}

TEST_CASE(s8_parameter_shadowing_and_live_globals)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=99", "99");
    REPLY(c, "def line(x)=a*x+b", "defined");
    REPLY(c, "line(3)", "error UNDEFINED_VARIABLE at 1");
    REPLY(c, "a=2", "2");
    REPLY(c, "b=1", "1");
    REPLY(c, "line(3)", "7");
    REPLY(c, "a=-4", "-4");
    REPLY(c, "line(3)", "-11");
    REPLY(c, "vars", "a = -4\nb = 1\nx = 99");
}

TEST_CASE(s8_caller_locals_do_not_leak)
{
    Calculator c;
    c.enable_advanced();

    // The argument uses outer's x, but inner reads the global x.
    REPLY(c, "def inner(y)=x+y", "defined");
    REPLY(c, "def outer(x)=inner(x+1)", "defined");
    REPLY(c, "outer(2)", "error UNDEFINED_VARIABLE at 1");
    REPLY(c, "x=10", "10");
    REPLY(c, "outer(2)", "13");
    REPLY(c, "vars", "x = 10");
}

TEST_CASE(s8_answer_history_and_clear)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "5", "5");
    REPLY(c, "def shift(t) = ans+t", "defined");
    REPLY(c, "funcs", "shift(t) = ans+t");
    CHECK(c.answer() == 5);
    CHECK(c.history().size() == 1);
    REPLY(c, "shift(1)+shift(2)", "13");
    REPLY(c, "history", "1) 5 = 5\n2) shift(1)+shift(2) = 13");
    REPLY(c, "clear", "cleared");
    REPLY(c, "funcs", "empty");
    REPLY(c, "shift(1)", "error UNKNOWN_FUNCTION at 1");
    CHECK(!c.answer());
    CHECK(c.history().empty());
}

TEST_CASE(s8_body_error_preserves_assignment)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def inv(t)=  1 / t", "defined");
    REPLY(c, "a=8", "8");
    REPLY(c, "a=inv(0)", "error DIVISION_BY_ZERO at 3");
    REPLY(c, "vars", "a = 8");
    CHECK(c.answer() == 8);
    CHECK(c.history().size() == 1);
    REPLY(c, "a=inv(4)", "0.25");
}

TEST_CASE(s8_direct_recursion_and_nested_arguments)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def step(t)=1+step(t-1)", "defined");
    REPLY(c, "step(3)", "error RECURSIVE_CALL at 3");
    CHECK(c.history().empty());
    REPLY(c, "def step(t)=t+1", "defined");

    // The inner call finishes before the outer call enters its body.
    REPLY(c, "step(step(3))", "5");
}

TEST_CASE(s8_indirect_recursion)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def red(x)=blue(x)", "defined");
    REPLY(c, "def blue(x)=green(x)", "defined");
    REPLY(c, "def green(x)=x + red(x)", "defined");
    REPLY(c, "red(2)", "error RECURSIVE_CALL at 5");
    CHECK(!c.answer());
    REPLY(c, "def green(x)=x^2", "defined");
    REPLY(c, "red(2)", "4");
}

TEST_CASE(s8_call_depth_boundary)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def a(x)=x+1", "defined");
    REPLY(c, "def b(x)=a(x)+1", "defined");
    REPLY(c, "def c(x)=b(x)+1", "defined");
    REPLY(c, "def d(x)=c(x)+1", "defined");
    REPLY(c, "def e(x)=d(x)+1", "defined");
    REPLY(c, "def f(x)=e(x)+1", "defined");
    REPLY(c, "def g(x)=f(x)+1", "defined");
    REPLY(c, "def h(x)=g(x)+1", "defined");
    REPLY(c, "def i(x)=h(x)+1", "defined");
    REPLY(c, "h(0)", "8");
    REPLY(c, "i(0)", "error CALL_LIMIT at 1");
    CHECK(c.answer() == 8);
    CHECK(c.history().size() == 1);
    REPLY(c, "h(1)", "9");
}

TEST_CASE(s8_call_count_boundary)
{
    Calculator c;
    c.enable_advanced();

    // Evaluating f makes 1 + 2 + 4 + 8 + 16 + 32 = 63 calls across six levels.
    REPLY(c, "def a(x)=x", "defined");
    REPLY(c, "def b(x)=a(x)+a(x)", "defined");
    REPLY(c, "def c(x)=b(x)+b(x)", "defined");
    REPLY(c, "def d(x)=c(x)+c(x)", "defined");
    REPLY(c, "def e(x)=d(x)+d(x)", "defined");
    REPLY(c, "def f(x)=e(x)+e(x)", "defined");
    REPLY(c, "f(1)+a(1)", "33");
    REPLY(c, "f(1)+a(1)+a(1)", "error CALL_LIMIT at 11");
    CHECK(c.answer() == 33);
    CHECK(c.history().size() == 1);
    REPLY(c, "f(2)+a(2)", "66");
}

// Step 9 | Root finding by bisection
TEST_CASE(s9_missing_formula)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "solve 0 2", "error NO_FORMULA at 1");
    REPLY(c, "  solve 0", "error ARITY at 3");
    REPLY(c, "solve 0 1 2", "error ARITY at 1");
    REPLY(c, " solve -1 a", "error SYNTAX at 2");
    REPLY(c, "solve -1 3e2", "error SYNTAX at 1");
    REPLY(c, "solve 0 1000000000001", "error OUT_OF_RANGE at 1");
    CHECK(!c.answer());
    CHECK(c.history().empty());
}

TEST_CASE(s9_positive_irrational_root)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x^2 - 2", "saved");
    REAL(c, "solve 0 2", std::sqrt(2.0), 1e-7);
    REPLY(c, "vars", "empty");
}

TEST_CASE(s9_decreasing_function)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula -x^3 - 2", "saved");
    REAL(c, "solve -2 0", -std::cbrt(2.0), 1e-7);
}

TEST_CASE(s9_endpoint_roots)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x - 3", "saved");
    REAL(c, "solve 3 8", 3.0, 1e-7);
    REAL(c, "solve -2 3", 3.0, 1e-7);
    REPLY(c, "formula x*(x-1)", "saved");
    REAL(c, "solve 0 1", 0.0, 1e-7);
}

TEST_CASE(s9_signed_decimal_bounds)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula 8*x + 3", "saved");
    REAL(c, "solve -0.75 +0.5", -0.375, 1e-7);
}

TEST_CASE(s9_same_sign_endpoints)
{
    Calculator c;
    c.enable_advanced();

    // The function touches zero at x = 1 without changing sign.
    REPLY(c, "formula (x-1)^2", "saved");
    REPLY(c, "solve 0 2", "error NO_BRACKET at 1");
    REPLY(c, "formula x^2+1", "saved");
    REPLY(c, "solve -2 2", "error NO_BRACKET at 1");
}

TEST_CASE(s9_invalid_interval)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x", "saved");
    REPLY(c, "solve 2 1", "error DOMAIN at 1");
    REPLY(c, "solve 1 1", "error DOMAIN at 1");

    // This step function changes sign without ever reaching zero.
    const ScalarFunction jump = [](double x) { return x < 0.3 ? -1.0 : 1.0; };
    ERROR(bisect(jump, 0.0, 1.0, 7), NoConvergence, 7);
    TEXT(format_error({ ErrorCode::NoConvergence, 7 }),
         "error NO_CONVERGENCE at 7");
}

TEST_CASE(s9_singularity_preserves_state)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=7", "7");
    REPLY(c, "formula 1/x", "saved");
    REPLY(c, "solve -1 1", "error DIVISION_BY_ZERO at 2");
    CHECK(c.answer() == 7.0);
    CHECK(c.history().size() == 1);
    REPLY(c, "vars", "x = 7");
    REAL(c, "eval", 1.0 / 7.0, 1e-7);
}

TEST_CASE(s9_user_function_and_current_coefficient)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def sq(t) = t^2", "defined");
    REPLY(c, "formula sq(x)-a", "saved");
    REPLY(c, "a=9", "9");
    REAL(c, "solve 0 5", 3.0, 1e-7);
    REPLY(c, "a=16", "16");
    REAL(c, "solve 0 5", 4.0, 1e-7);
}

TEST_CASE(s9_single_history_entry)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=10", "10");
    REPLY(c, "formula x^2-2", "saved");
    REAL(c, "  solve 0 2  ", std::sqrt(2.0), 1e-7);
    CHECK(c.history().size() == 2);
    TEXT(c.history().back().expression, "solve 0 2");
    CHECK(c.answer().has_value());
    CHECK(std::abs(*c.answer() - std::sqrt(2.0)) <= 1e-7);
    NUMBER(c.history().back().result, *c.answer());
    REPLY(c, "vars", "x = 10");
    REAL(c, "eval", 98.0, 1e-7);
}

TEST_CASE(s9_frozen_answer)
{
    Calculator c;
    c.enable_advanced();

    // Every sample must use the value of ans from before the command.
    REPLY(c, "7", "7");
    REPLY(c, "formula 3*x-ans", "saved");
    REAL(c, "solve 0 4", 7.0 / 3.0, 1e-7);
    CHECK(c.history().size() == 2);
}

TEST_CASE(s9_retry_after_undefined_variable)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x - b", "saved");
    REPLY(c, "solve 0 8", "error UNDEFINED_VARIABLE at 5");
    CHECK(!c.answer());
    CHECK(c.history().empty());
    REPLY(c, "b=5", "5");
    REAL(c, "solve 0 8", 5.0, 1e-7);
}

// Step 10 | Central differences and composite Simpson's rule
TEST_CASE(s10_missing_formula)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "diff 2", "error NO_FORMULA at 1");
    REPLY(c, "   diff", "error ARITY at 4");
    REPLY(c, "diff 1+1", "error SYNTAX at 1");
    REPLY(c, "integrate 0 1", "error ARITY at 1");
    REPLY(c, "integrate 0 pi 10", "error SYNTAX at 1");
    REPLY(c, "integrate 0 1 10", "error NO_FORMULA at 1");
    CHECK(c.history().empty());
}

TEST_CASE(s10_derivative_polynomial)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x^3-2*x+1", "saved");
    REAL(c, "diff -2", 10.0, 1e-5);
    REAL(c, "diff 0", -2.0, 1e-5);
}

TEST_CASE(s10_derivative_trigonometric)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula sin(x)", "saved");
    REAL(c, "diff 0.5", std::cos(0.5), 1e-5);
}

TEST_CASE(s10_derivative_step_size)
{
    Calculator c;
    c.enable_advanced();

    // The exact derivative is zero at both points, so the result reveals the
    // step size.
    REPLY(c, "formula 100000000*(x-100)^3", "saved");
    REAL(c, "diff 100", 100.0, 1e-5);
    REPLY(c, "formula 100000000*(x-0.25)^3", "saved");
    REAL(c, "diff 0.25", 0.01, 1e-5);
}

TEST_CASE(s10_derivative_invalid_sample)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "6", "6");
    REPLY(c, "formula sqrt(x)", "saved");
    REPLY(c, "diff 0", "error DOMAIN at 1");
    CHECK(c.answer() == 6.0);
    CHECK(c.history().size() == 1);
    REAL(c, "diff 4", 0.25, 1e-5);
    REPLY(c, "  diff 1000000000000", "error OUT_OF_RANGE at 3");
    const ScalarFunction steep = [](double x) { return x * 2.0e12; };
    ERROR(differentiate(steep, 0.0, 9), OutOfRange, 9);
}

TEST_CASE(s10_derivative_user_function)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def sq(t) = t^2", "defined");
    REPLY(c, "formula sq(x+1)", "saved");
    REAL(c, "diff 2", 6.0, 1e-5);
}

TEST_CASE(s10_derivative_isolation)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=17", "17");
    REPLY(c, "3", "3");
    REPLY(c, "formula ans*x", "saved");
    REAL(c, "diff 2", 3.0, 1e-5);
    CHECK(c.history().size() == 3);
    TEXT(c.history().back().expression, "diff 2");
    CHECK(c.answer().has_value());
    CHECK(std::abs(*c.answer() - 3.0) <= 1e-5);
    REPLY(c, "vars", "x = 17");
}

TEST_CASE(s10_simpson_cubic)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x^3", "saved");
    REAL(c, "integrate 0 2 2", 4.0, 1e-7);
    REAL(c, "integrate -1 2 10", 3.75, 1e-7);
}

TEST_CASE(s10_simpson_weights)
{
    Calculator c;
    c.enable_advanced();

    // The exact integral is 1/5. Simpson's estimate depends on the panel count.
    REPLY(c, "formula x^4", "saved");
    REAL(c, "integrate 0 1 2", 5.0 / 24.0, 1e-7);
    REAL(c, "integrate 0 1 4", 77.0 / 384.0, 1e-7);
}

TEST_CASE(s10_integral_upper_step_limit)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def wave(t)=sin(t)", "defined");
    REPLY(c, "formula wave(x)", "saved");
    REAL(c, "integrate 0 3.141592653589793 1000", 2.0, 1e-7);
}

TEST_CASE(s10_reversed_bounds)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x^2", "saved");
    REAL(c, "integrate 3 0 6", -9.0, 1e-7);
}

TEST_CASE(s10_equal_bounds)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula exp(x)", "saved");
    REPLY(c, "integrate 3 3 1", "error DOMAIN at 1");
    REPLY(c, "formula 1/(x+0.5)", "saved");
    REAL(c, "integrate -0.5 -0.5 4", 0.0, 1e-7);
    CHECK(c.history().size() == 1);
    CHECK(c.answer() == 0.0);
}

TEST_CASE(s10_invalid_steps)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "formula x", "saved");
    REPLY(c, "integrate 0 1 0", "error DOMAIN at 1");
    REPLY(c, "integrate 0 1 3", "error DOMAIN at 1");
    REPLY(c, "integrate 0 1 4.5", "error DOMAIN at 1");
    REPLY(c, "integrate 0 1 1002", "error DOMAIN at 1");
    const ScalarFunction large = [](double) { return 1.0e12; };
    ERROR(integrate(large, 0, 2, 2, 4), OutOfRange, 4);
    NUMBER(integrate(large, 0, 1, 2, 4), 1.0e12);
    CHECK(c.history().empty());
}

TEST_CASE(s10_integral_invalid_sample)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=8", "8");
    REPLY(c, "formula 1/(x-1)", "saved");
    REPLY(c, "integrate 0 2 4", "error DIVISION_BY_ZERO at 2");
    CHECK(c.answer() == 8.0);
    CHECK(c.history().size() == 1);
    REPLY(c, "vars", "x = 8");
}

TEST_CASE(s10_integral_frozen_state)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "x=25", "25");
    REPLY(c, "a=3", "3");
    REPLY(c, "formula ans*x+a", "saved");
    REAL(c, "  integrate 0 2 20  ", 12.0, 1e-7);
    CHECK(c.history().size() == 3);
    TEXT(c.history().back().expression, "integrate 0 2 20");
    CHECK(c.answer().has_value());
    CHECK(std::abs(*c.answer() - 12.0) <= 1e-7);
    NUMBER(c.history().back().result, *c.answer());
    REPLY(c, "vars", "a = 3\nx = 25");
}

TEST_CASE(s10_combined_session)
{
    Calculator c;
    c.enable_advanced();

    REPLY(c, "def sq(t) = t^2", "defined");
    REPLY(c, "formula sq(x)-4", "saved");
    REAL(c, "solve 0 3", 2.0, 1e-7);
    REAL(c, "diff 2", 4.0, 1e-5);
    REAL(c, "integrate 0 3 12", -3.0, 1e-7);
    CHECK(c.history().size() == 3);
    TEXT(c.history()[0].expression, "solve 0 3");
    TEXT(c.history()[1].expression, "diff 2");
    TEXT(c.history()[2].expression, "integrate 0 3 12");
    REPLY(c, "vars", "empty");
    REPLY(c, "clear", "cleared");
    REPLY(c, "diff 2", "error NO_FORMULA at 1");
}

#endif  // CALCULATOR_ADVANCED

}  // namespace

#endif  // CALCULATOR_TESTS
