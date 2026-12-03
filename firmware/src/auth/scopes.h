#pragma once

#include <Arduino.h>
#include "kvm/profile.h"

// Scopes are bits of a 64-bit mask. Each action of the KVM in use owns one (its `scope`, see kvm/profile.h).
// The log scope is the one that is not an action. Its bit is reserved in every profile.
static const uint64_t SCOPE_LOG_READ = 1ull << 18;

// Every action of the KVM in use, and those plus reading the log
uint64_t scopeActionsAll();
uint64_t scopeAll();
uint64_t scopeActionsAll(const KvmProfile &profile);
uint64_t scopeAll(const KvmProfile &profile);

// A group of actions, named "actions:<group id>"
struct ScopeGroup {
  const char *name;
  const char *label;
  uint64_t mask;
};

size_t scopeGroupCount();
const ScopeGroup &scopeGroup(size_t index);

// Name of a single scope bit, or "" if no action of the KVM in use has it
const char *scopeName(uint64_t bit);

// Appends names of every scope in `mask` as a JSON array body
void appendScopeNamesJson(String &out, uint64_t mask);
void appendScopeNamesJson(const KvmProfile &profile, String &out, uint64_t mask);

// Parses a comma-separated list of scope names
bool scopesFromNames(const String &list, uint64_t &mask, String &bad);
bool scopesFromNames(const KvmProfile &profile, const String &list, uint64_t &mask, String &bad);
