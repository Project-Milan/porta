#pragma once
// PORTA_LIFETIMEBOUND: marks a parameter (or, after a member function's parameter list, `*this`)
// whose referent the result or the constructed object keeps referring to. Clang then rejects a
// temporary passed there (-Wdangling). Empty on compilers without it.
//
//   explicit Parser(const std::string& source PORTA_LIFETIMEBOUND);
//   std::string_view name() const PORTA_LIFETIMEBOUND;

#if defined(__has_cpp_attribute)
#if __has_cpp_attribute(clang::lifetimebound)
#define PORTA_LIFETIMEBOUND [[clang::lifetimebound]]
#endif
#endif
#ifndef PORTA_LIFETIMEBOUND
#define PORTA_LIFETIMEBOUND
#endif
