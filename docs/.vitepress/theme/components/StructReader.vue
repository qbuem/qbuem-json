<!-- How read<T>() and fuse<T>() match keys with members. The steps follow
     DirectReader::reflected() in qbuem_json.hpp. -->
<script setup lang="ts">
import { computed, ref } from 'vue'
import Steps from './Steps.vue'

const members = [
  { type: 'int64_t', name: 'id', start: '0' },
  { type: 'std::string', name: 'customer', start: '""' },
  { type: 'double', name: 'total', start: '0' },
]
const inputs = [
  { label: 'Keys in order', entries: [['id', '42'], ['customer', '"Kim"'], ['total', '9.5']] },
  { label: 'Other order, unknown key', entries: [['id', '42'], ['note', '{"by":[1]}'], ['total', '9.5'], ['customer', '"Kim"']] },
]
const chosen = ref(0)
const step = ref(0)
const entries = computed(() => inputs[chosen.value].entries)

interface Step { say: string; at: number; member: number; set: Record<string, string>; skip?: boolean }
const steps = computed(() => {
  const list = entries.value
  const set: Record<string, string> = {}
  const out: Step[] = []
  const add = (say: string, at: number, member = -1, skip = false) => out.push({ say, at, member, set: { ...set }, skip })
  add('The struct is there from the start, with its default values. Nothing else is built.', -1)
  let at = 0
  // First part: the members in the order of the struct.
  members.forEach((m, k) => {
    if (at === list.length) return
    const [key, value] = list[at]
    if (key !== m.name) return add(`Is the next key "${m.name}"? No, it is "${key}". ${k + 1 < members.length ? 'On to the next member.' : 'That was the last member.'}`, at, k)
    set[m.name] = value
    add(`Is the next key "${m.name}"? Yes: one comparison, and the value is checked and stored in the same step.`, at, k)
    at++
  })
  // Second part: whatever is left, by hash.
  for (; at < list.length; at++) {
    const [key, value] = list[at]
    const k = members.findIndex((m) => m.name === key)
    if (k < 0) {
      add(`"${key}" is looked up by its hash: no such member. Its value is skipped, but still checked.`, at, -1, true)
    } else {
      set[key] = value
      add(`"${key}" is looked up by its hash, compared, and stored.`, at, k)
    }
  }
  add('The closing bracket: done. There was no tape, and the only memory taken is what your members need.', list.length)
  return out
})
const now = computed(() => steps.value[step.value])
function choose(i: number) {
  chosen.value = i
  step.value = 0
}
</script>

<template>
  <div>
    <div class="qa-tabs">
      <button v-for="(input, i) in inputs" :key="input.label" :class="{ on: i === chosen }" @click="choose(i)">{{ input.label }}</button>
    </div>
    <Steps :key="chosen" v-model="step" title="From text into a struct" :captions="steps.map((s) => s.say)">
      <code class="qa-text">{<template v-for="([key, value], i) in entries" :key="key"><component :is="i === now.at ? 'mark' : 'span'" :class="{ skip: now.skip }">"{{ key }}":{{ value }}</component>{{ i + 1 < entries.length ? ',' : '' }}</template>}</code>
      <ol class="qa-members">
        <li v-for="(m, k) in members" :key="m.name" :class="{ on: k === now.member, set: m.name in now.set }">
          <small>{{ m.type }}</small><b>{{ m.name }}</b><code>{{ now.set[m.name] ?? m.start }}</code>
        </li>
      </ol>
    </Steps>
  </div>
</template>
