<!-- Parsing into the tape and a lookup in it. The nodes come from the library itself:
     data/library.json is written by tests/docs/page_data.cpp. -->
<script setup lang="ts">
import { computed, ref } from 'vue'
import library from '../data/library.json'
import Steps from './Steps.vue'

const { json, nodes } = library.samples.find((s) => s.label === 'Array')!
const wanted = 'b'
const step = ref(0)

const isStart = (i: number) => nodes[i].type.endsWith('Start')
const isEnd = (i: number) => nodes[i].type.endsWith('End')
const source = (i: number) => {
  const n = nodes[i]
  if (n.type === 'StringRaw') return [n.offset - 1, n.offset + n.length + 1]
  if (n.type === 'BooleanTrue') return [n.offset, n.offset + 4]
  return isStart(i) || isEnd(i) ? [n.offset, n.offset + 1] : [n.offset, n.offset + n.length]
}
const text = (i: number) => json.slice(...(source(i) as [number, number]))
const startOf = (end: number) => nodes.findIndex((n, i) => isStart(i) && i + n.length - 1 === end)

interface Step { say: string; written: number; at: number; jump?: [number, number]; hit?: boolean }
const steps = computed(() => {
  const out: Step[] = [{ say: 'The text is yours and stays where it is. The tape is one empty array.', written: 0, at: -1 }]
  nodes.forEach((n, i) => {
    let say = `A number: checked, not converted. The node says where it is: byte ${n.offset}, length ${n.length}.`
    if (n.type === 'StringRaw') say = `A string: checked to be valid UTF-8, not copied. The node says where it is: byte ${n.offset}, length ${n.length}.`
    if (n.type.startsWith('Boolean')) say = 'true needs nothing but its type.'
    if (isStart(i)) say = 'An opening bracket. How many nodes belong to it is not known yet.'
    if (isEnd(i)) say = `The end of tape[${startOf(i)}]: it covers ${nodes[startOf(i)].length} nodes, and its node gets that count.`
    out.push({ say, written: i + 1, at: i })
  })
  let i = 1 // the first key
  const all = nodes.length
  out[out.length - 1].say += ' The document is complete, and valid.'
  while (text(i) !== `"${wanted}"`) {
    out.push({ say: `Now root["${wanted}"]. The first key is ${text(i)}: not this one.`, written: all, at: i })
    const value = i + 1
    const next = value + (isStart(value) ? nodes[value].length : 1)
    out.push({ say: `Its value covers ${nodes[value].length} nodes, so the next key is tape[${value} + ${nodes[value].length}] = tape[${next}]. One step, however long the array is.`, written: all, at: next, jump: [value, next] })
    i = next
  }
  out.push({ say: `tape[${i}] is ${text(i)}: found. The value is the node behind it.`, written: all, at: i, hit: true })
  out.push({ say: `as<bool>() looks at tape[${i + 1}] and returns ${text(i + 1)}. A number would be converted now, not earlier.`, written: all, at: i + 1, hit: true })
  return out
})
const now = computed(() => steps.value[step.value])
const mark = computed(() => (now.value.at < 0 ? [0, 0] : source(now.value.at)))
function detail(i: number) {
  if (isStart(i)) {
    const known = now.value.written >= i + nodes[i].length
    return known ? `${nodes[i].length} nodes` : '? nodes'
  }
  return nodes[i].length && nodes[i].type !== 'BooleanTrue' ? `@${nodes[i].offset}, ${nodes[i].length}` : `@${nodes[i].offset}`
}
const jumped = (i: number) => !!now.value.jump && i > now.value.jump[0] && i < now.value.jump[1]
</script>

<template>
  <Steps v-model="step" title="From text to tape, and a lookup" :captions="steps.map((s) => s.say)">
    <code class="qa-text">{{ json.slice(0, mark[0]) }}<mark>{{ json.slice(...(mark as [number, number])) }}</mark>{{ json.slice(mark[1]) }}</code>
    <ol class="qa-cells">
      <li v-for="(n, i) in nodes" :key="i"
          :class="{ off: i >= now.written, on: i === now.at, from: now.jump?.[0] === i, skipped: jumped(i), hit: now.hit && i === now.at }">
        <small>tape[{{ i }}]</small><b>{{ text(i) }}</b><small>{{ detail(i) }}</small>
      </li>
    </ol>
  </Steps>
</template>
