<!-- The messages come from the library itself: data/library.json. -->
<script setup lang="ts">
import { computed, ref } from 'vue'
import library from '../data/library.json'

type Id = keyof typeof library.errors
interface Case { id: Id; title: string; code: string; fix: string }
const groups: { name: string; type: string; cases: Case[] }[] = [
  { name: 'The text is not JSON', type: 'qbuem::parse_error', cases: [
    { id: 'unterminated', title: 'String without an end', code: '{ "name": "Alice }', fix: 'Add the closing quote. Or the text was cut off: check that everything has arrived.' },
    { id: 'trailing-comma', title: 'Comma too many', code: '{ "a": 1, "b": 2, }', fix: 'Remove the last comma. JavaScript allows it, JSON does not.' },
    { id: 'escape', title: 'Unknown escape', code: '{ "path": "C:\\Users" }', fix: 'A backslash in a string is written \\\\. qbuem::write() does that for you.' },
    { id: 'missing-brace', title: 'Missing bracket', code: '{ "a": { "b": 1 }', fix: 'Usually the text was cut off.' },
    { id: 'utf8', title: 'Not UTF-8', code: '{ "name": "caf\\xE9" }   // Latin-1', fix: 'Convert the text to UTF-8 where it comes from.' },
  ] },
  { name: 'JSON, but not what you asked for', type: 'std::runtime_error', cases: [
    { id: 'type', title: 'Another type', code: 'root["name"].as<int>()        // "name": "Alice"', fix: 'root["name"] | 0 gives a default, try_as<int>() an optional.' },
    { id: 'missing', title: 'No such member', code: 'root["age"].as<int>()', fix: 'root["age"] | 0 gives a default, find("age") an optional.' },
    { id: 'overflow', title: 'Number too large', code: 'root["big"].as<int64_t>()     // 999999999999999999999', fix: 'Use double, or let the sender write it as a string.' },
    { id: 'assign', title: 'Writing to a missing member', code: 'root["age"] = 30;', fix: 'root.set("age", 30) adds a member.' },
  ] },
  { name: 'A struct that does not fit', type: 'std::runtime_error', cases: [
    { id: 'read', title: 'read<T>', code: 'struct Config { int timeout_ms = 0; };\nqbuem::read<Config>(R"({ "timeout_ms": "500" })");', fix: 'Correct the sender, or make the member a string.' },
    { id: 'fuse_strict', title: 'fuse_strict<T>', code: 'struct Config { int timeout_ms = 0; };\nqbuem::fuse_strict<Config>(R"({ "timeout_ms": "500" })");', fix: 'fuse<T>, without strict, would leave the member at 0 and say nothing.' },
  ] },
]
const id = ref<Id>('unterminated')
const group = computed(() => groups.find((g) => g.cases.some((c) => c.id === id.value))!)
const chosen = computed(() => group.value.cases.find((c) => c.id === id.value)!)
</script>

<template>
  <div class="qa qa-errors">
    <nav>
      <template v-for="g in groups" :key="g.name">
        <strong>{{ g.name }}</strong>
        <button v-for="c in g.cases" :key="c.id" :class="{ on: c.id === id }" @click="id = c.id">{{ c.title }}</button>
      </template>
    </nav>
    <dl aria-live="polite">
      <dt>You write</dt><dd><pre>{{ chosen.code }}</pre></dd>
      <dt>It throws <code>{{ group.type }}</code></dt><dd><pre>{{ library.errors[id] }}</pre></dd>
      <dt>What helps</dt><dd>{{ chosen.fix }}</dd>
    </dl>
  </div>
</template>
