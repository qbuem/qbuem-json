<!-- The nodes of small documents, bit by bit, as the library wrote them: data/library.json. -->
<script setup lang="ts">
import { computed, ref } from 'vue'
import library from '../data/library.json'

const samples = library.samples
const chosen = ref(0)
const selected = ref(1)
const sample = computed(() => samples[chosen.value])
const node = computed(() => sample.value.nodes[selected.value])
const bits = (value: number, from: number, count: number) =>
  Math.floor(value / 2 ** from % 2 ** count).toString(2).padStart(count, '0')
const container = computed(() => /Start$/.test(node.value.type))
const words = ['nothing', 'a comma', 'a colon']
const slice = (n: (typeof node)['value']) => {
  if (n.type === 'StringRaw' || n.type === 'Integer' || n.type.startsWith('N') && n.length || n.type === 'Double')
    return sample.value.json.slice(n.offset, n.offset + n.length)
  return { BooleanTrue: 'true', BooleanFalse: 'false', Null: 'null' }[n.type] ?? sample.value.json[n.offset]
}
const length = computed(() => {
  const n = node.value
  if (container.value) return `${n.length} nodes from here to its end, both included`
  if (/End$/.test(n.type)) return 'not used'
  return `${n.length} bytes`
})
function choose(i: number) {
  chosen.value = i
  selected.value = 1
}
</script>

<template>
  <div>
    <div class="qa-tabs">
      <button v-for="(s, i) in samples" :key="s.label" :class="{ on: i === chosen }" @click="choose(i)">{{ s.label }}</button>
    </div>
    <figure class="qa">
      <figcaption>Choose a node</figcaption>
      <code class="qa-text">{{ sample.json }}</code>
      <div class="qa-cells" role="group">
        <button v-for="(n, i) in sample.nodes" :key="i" :class="{ on: i === selected }" @click="selected = i">
          <small>tape[{{ i }}]</small><b>{{ slice(n) }}</b><small>{{ n.type }}</small>
        </button>
      </div>
      <table class="qa-bits">
        <tbody>
          <tr><th>meta 31–28</th><td><code>{{ bits(node.meta, 28, 4) }}</code></td><td>type {{ node.tag }}, <code>{{ node.type }}</code></td></tr>
          <tr><th>meta 27–26</th><td><code>{{ bits(node.meta, 26, 2) }}</code></td><td>dump() writes {{ words[node.separator] }} in front</td></tr>
          <tr><th>meta 25–0</th><td><code>{{ bits(node.meta, 0, 26) }}</code></td><td>{{ length }}</td></tr>
          <tr><th>offset</th><td><code>{{ node.offset }}</code></td><td>its place in the text</td></tr>
        </tbody>
      </table>
    </figure>
  </div>
</template>
