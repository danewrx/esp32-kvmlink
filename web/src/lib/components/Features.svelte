<script lang="ts">
	import { reveal } from '../reveal';
	import MockDashboard from './mock/MockDashboard.svelte';
	import MockLog from './mock/MockLog.svelte';
	import MockUpdate from './mock/MockUpdate.svelte';
	import Automation from './Automation.svelte';

	const rows = [
		{
			eyebrow: 'Dashboard', a: 'A dashboard for your KVM.', b: 'On your network.', id: 'dash',
			p: 'Switch inputs and use model-specific controls for monitor focus, USB, audio and lighting, from your phone or desktop.',
			bullets: [
				['Labelled controls', "buttons come from your KVM's profile."],
				['Works on mobile', 'a bottom bar on small screens.'],
				['Themes', 'light or dark, with a choice of accent colour.']
			]
		},
		{
			eyebrow: 'Activity log', a: 'See what happened.', b: 'And who did it.', id: 'log',
			p: 'Every action is logged with its source, result and how long it took.',
			bullets: [
				['Sources', 'signed-in users or named API keys.'],
				['Results', 'success or the reason it failed.'],
				['Wi-Fi history', 'recent signal strength on the home page.']
			]
		},
		{
			eyebrow: 'Updates', a: 'Signed updates.', b: 'Safe rollbacks.', id: 'update',
			p: 'Install new firmware from the dashboard. Every release is signed, and a failed update rolls back automatically.',
			bullets: [
				['Verified', 'signature and checksum checked before install.'],
				['Resumable', 'downloads continue after Wi-Fi drops.'],
				['Kept', 'Wi-Fi, accounts, keys and profiles survive updates.']
			]
		}
	];
</script>

<section id="features">
	<div class="wrap rows">
		{#each rows as r, i (r.id)}
			<article class="row" class:flip={i % 2 === 1} use:reveal>
				<div class="copy">
					<p class="eyebrow">{r.eyebrow}</p>
					<h2>{r.a}<span class="soft">{r.b}</span></h2>
					<p class="para">{r.p}</p>
					<ul class="checks">
						{#each r.bullets as [l, t] (l)}<li><b>{l}</b> — {t}</li>{/each}
					</ul>
				</div>
				<div class="vis">
					{#if i === 0}<MockDashboard crop />{:else if i === 1}<MockLog />{:else}<MockUpdate />{/if}
				</div>
			</article>
		{/each}
		<Automation />
	</div>
</section>

<style>
	.rows { display: grid; gap: 24px; }
	.row { display: grid; grid-template-columns: minmax(0, 5fr) minmax(0, 6fr); gap: clamp(32px, 5vw, 64px); align-items: center; background: var(--glass); backdrop-filter: blur(18px); border: 1px solid var(--line); border-radius: 16px; padding: clamp(24px, 5vw, 64px); box-shadow: var(--shadow-card); }
	.row.flip { grid-template-columns: minmax(0, 6fr) minmax(0, 5fr); }
	.row.flip .copy { order: 2; }
	h2 { font-size: clamp(30px, 3.6vw, 44px); }
	.para { color: var(--muted); margin: 18px 0 24px; }
	@media (max-width: 860px) {
		.row, .row.flip { grid-template-columns: 1fr; }
		.row.flip .copy { order: 0; }
	}
</style>
