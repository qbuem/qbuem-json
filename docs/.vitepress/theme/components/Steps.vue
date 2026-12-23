<!-- A drawing that is told in steps: buttons, the explanation of the step, and the drawing. -->
<script setup lang="ts">
import { computed, onUnmounted, ref } from 'vue'

const props = defineProps<{ title: string; captions: string[] }>()
const step = defineModel<number>({ default: 0 })
const last = computed(() => props.captions.length - 1)
const playing = ref(false)
let timer: ReturnType<typeof setInterval> | undefined

function stop() {
  playing.value = false
  clearInterval(timer)
}
function go(to: number) {
  stop()
  step.value = Math.min(Math.max(to, 0), last.value)
}
function play() {
  if (playing.value) return stop()
  if (step.value === last.value) step.value = 0
  playing.value = true
  timer = setInterval(() => {
    if (step.value < last.value) step.value++
    if (step.value === last.value) stop()
  }, 2200)
}
onUnmounted(stop)
</script>

<template>
  <figure class="qa" :aria-label="title">
    <figcaption>{{ title }}</figcaption>
    <div class="qa-stage"><slot /></div>
    <p class="qa-say" aria-live="polite">{{ captions[step] }}</p>
    <div class="qa-controls">
      <button @click="play">{{ playing ? 'Pause' : step === last ? 'Again' : 'Play' }}</button>
      <button :disabled="step === 0" @click="go(step - 1)">Back</button>
      <button :disabled="step === last" @click="go(step + 1)">Next</button>
      <span>{{ step + 1 }} / {{ last + 1 }}</span>
    </div>
  </figure>
</template>
