// Names that the examples in the documentation take for granted. See examples.py.
#pragma once
#include <qbuem_json/qbuem_json.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <deque>
#include <fstream>
#include <iostream>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

// What came in, what is parsed.
extern std::string body, json, input, text, line;
extern qbuem::Document doc;
extern qbuem::Value root;
extern const std::atomic<bool> running;

// What the program around the example does. Any arguments.
template <typename... T> void use(T &&...);
template <typename... T> void send(T &&...);
template <typename... T> void process(T &&...);
template <typename... T> void log_error(T &&...);
std::optional<std::string> next_message();
