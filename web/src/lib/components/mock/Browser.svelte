<script lang="ts">
	import type { Snippet } from 'svelte';
	let { children, crop = false }: { children: Snippet; crop?: boolean } = $props();
</script>

<!-- Container-query sizing: 1em inside = 1/64 of the width, so every mock scales as a unit. -->
<div class="scaler">
	<div class="win" class:crop>
		<div class="bar">
			<span class="dots"><i></i><i></i><i></i></span>
			<span class="url">kvmlink.local</span>
			<span class="dots ghost"><i></i><i></i><i></i></span>
		</div>
		<div class="body">{@render children()}</div>
	</div>
</div>

<style>
	.scaler { container-type: inline-size; width: 100%; }
	.win {
		font-size: 1.5625cqw; border-radius: 16px; background: #111; overflow: hidden;
		box-shadow: var(--shadow-win); border: 1px solid var(--line-2);
		font-family: var(--mono); text-align: left;
	}
	.bar { display: flex; align-items: center; justify-content: space-between; padding: 1em 1.4em; background: #1a1a1a; border-bottom: 1px solid var(--line); }
	.dots { display: flex; gap: .6em; width: 6em; }
	.dots.ghost { visibility: hidden; }
	.dots i { width: .95em; height: .95em; border-radius: 50%; background: #3a3a3f; }
	.url { font: 500 1.05em/1 var(--sans); color: var(--muted); background: #0c0c0c; padding: .55em 3.4em; border-radius: 999px; }
	.body { background: #000; }
	.crop .body { max-height: 38em; overflow: hidden; }
</style>
