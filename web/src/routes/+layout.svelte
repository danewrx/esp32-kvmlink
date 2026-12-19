<script lang="ts">
	import { asset } from '$app/paths';
	import { page } from '$app/state';
	import '../app.css';
	import type { LayoutProps } from './$types';

	let { children }: LayoutProps = $props();

	const column = (side: 'l' | 'r', speed: number, step: number, start: number, sizes: number[]) =>
		sizes.map((size, i) => ({
			x: `${side === 'l' ? -(2 + ((i * 3) % 6)) : 1 + ((i * 4) % 6)}vw`,
			side,
			y: start + i * step,
			size,
			rot: (i % 2 ? 1 : -1) * (8 + ((i * 7) % 15)),
			blur: Math.round(size / 3),
			op: 0.08 + (i % 3) * 0.015,
			speed
		}));
	const caps = [
		...column('l', 60, 38, 0, [16, 12, 18, 13, 17]),
		...column('r', 100, 38, 16, [14, 18, 12, 16, 13, 17])
	];
	let root: HTMLElement | undefined = $state();
	function move() {
		if (!root) return;
		const max = document.documentElement.scrollHeight - innerHeight;
		root.style.setProperty('--p', String(max > 0 ? Math.min(scrollY / max, 1) : 0));
	}
	$effect(move);
</script>

<svelte:window onscroll={move} onresize={move} />

{#if !page.route.id?.startsWith('/docs')}
<div class="backdrop" aria-hidden="true" bind:this={root}>
	{#each caps as c, i (i)}
		<img class="cap" src={asset('kvmlink-mark.svg')} alt="" style="{c.side === 'l' ? 'left' : 'right'}: {c.x}; top: {c.y}vh; width: {c.size}vw; --rot: {c.rot}deg; --speed: {c.speed}vh; filter: blur({c.blur}px); opacity: {c.op};" />
	{/each}
</div>
{/if}
{@render children()}
