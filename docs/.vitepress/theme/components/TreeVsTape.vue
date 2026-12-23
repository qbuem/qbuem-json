<!-- Allocations counted by tests/docs/page_data.cpp with GCC on Linux. -->
<script setup lang="ts">
import library from '../data/library.json'
const o = library.order
const rows = [
  { name: 'nlohmann::json::parse', note: 'a tree: every object, array and longer string is a block of its own', n: o.tree },
  { name: 'qbuem::read<Order>', note: 'the vector and the longer strings of your own struct', n: o.structs },
  { name: 'qbuem::parse, new Document', note: 'the document and its tape', n: o.document },
  { name: 'qbuem::parse, same Document again', note: 'the memory is there already', n: o.document_again },
]
</script>

<template>
  <figure class="qa">
    <figcaption>Allocations to read an order with 16 items ({{ o.bytes }} bytes)</figcaption>
    <ul class="qa-counts">
      <li v-for="r in rows" :key="r.name">
        <span><code>{{ r.name }}</code><small>{{ r.note }}</small></span>
        <i><b :style="{ width: (100 * r.n) / o.tree + '%' }"></b></i><em>{{ r.n }}</em>
      </li>
    </ul>
    <p class="qa-note">Counted, not estimated: <a href="https://github.com/qbuem/qbuem-json/blob/main/tests/docs/page_data.cpp">the program</a> runs in CI, which fails when these numbers change.</p>
  </figure>
</template>
