<script lang="ts">
	import { reveal } from '../reveal';
	import MockRofi from './mock/MockRofi.svelte';
	import MockKeys from './mock/MockKeys.svelte';
	import MockTerminal from './mock/MockTerminal.svelte';
</script>

<section id="automation">
	<div class="wrap">
		<div class="band" use:reveal>
			<div class="head">
				<h2>Automate anything.<span class="soft">It's just HTTP.</span></h2>
				<p>
					Create a scoped API key in the dashboard, then call it from a Stream Deck, a launcher like rofi, Home
					Assistant or your own scripts. The board serves interactive API docs at /docs.
				</p>
			</div>
			<div class="cols">
				<MockRofi />
				<div class="stack">
					<MockTerminal />
					<MockKeys />
				</div>
			</div>
		</div>
	</div>
</section>

<style>
	.band { background: var(--card); border: 1px solid var(--line); color: var(--ink); border-radius: 16px; padding: clamp(28px, 6vw, 80px); background-image: radial-gradient(60% 50% at 80% 0%, rgb(240 160 165 / .12), transparent); }
	.head { max-width: 640px; }
	.head p { color: var(--muted); margin-top: 20px; font-size: 17px; }
	.stack { display: grid; gap: 20px; min-width: 0; }
	.cols { display: grid; grid-template-columns: minmax(0, 2fr) minmax(0, 1fr); gap: 20px; align-items: stretch; margin-top: 48px; }
	@media (max-width: 860px) { .cols { grid-template-columns: 1fr; } }
</style>
