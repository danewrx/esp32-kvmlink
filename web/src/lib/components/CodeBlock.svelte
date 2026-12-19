<script lang="ts">
	import type { Snippet } from 'svelte';
	import { copyFrom } from '../copy';

	let { label = 'terminal', copyId, children }: { label?: string; copyId: string; children: Snippet } = $props();
	let text = $state('Copy');
	let timer: ReturnType<typeof setTimeout>;

	async function copy() {
		if (!(await copyFrom(copyId))) return;
		text = 'Copied';
		clearTimeout(timer);
		timer = setTimeout(() => (text = 'Copy'), 1500);
	}

	$effect(() => () => clearTimeout(timer));
</script>

<div class="code">
	<div class="titlebar">
		<span>{label}</span><button class="copy" type="button" aria-live="polite" onclick={copy}>{text}</button>
	</div>
	{@render children()}
</div>

<style>
	.code { background: var(--night); border-radius: 14px; overflow: hidden; text-align: left; color: #e6e6ea; box-shadow: 0 12px 28px -14px rgb(0 0 0 / .5); }
	.titlebar { display: flex; justify-content: space-between; align-items: center; padding: 10px 14px; background: var(--night-2); border-bottom: 1px solid rgb(255 255 255 / .08); font: 500 12px/1 var(--sans); color: #8a8a92; }
	.copy { background: rgb(255 255 255 / .08); border: 0; color: #e6e6ea; font: 500 12px/1 var(--sans); padding: 6px 10px; border-radius: 7px; cursor: pointer; }
	.copy:hover { background: rgb(255 255 255 / .16); }
	.code :global(pre) { margin: 0; padding: 16px 18px; font: 14px/1.6 var(--mono); overflow-x: auto; }
</style>
