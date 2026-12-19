<script lang="ts">
	import { resolve } from '$app/paths';
	import { reveal } from '../reveal';
	import CodeBlock from './CodeBlock.svelte';
	const R = 'https://github.com/danewrx/esp32-kvmlink';
	// install.sh / install.ps1 at the repo root fetch tools/flash.py and run it.
	const oses = [
		{ id: 'linux', name: 'Linux', cmd: 'curl -fsSL https://kvmlink.dane.gg/install | bash' },
		{ id: 'macos', name: 'macOS', cmd: 'curl -fsSL https://kvmlink.dane.gg/install | bash' },
		{ id: 'windows', name: 'Windows', cmd: 'irm https://kvmlink.dane.gg/install.ps1 | iex' }
	];
	let active = $state(oses[0]);
	// Preselect the visitor's OS after hydration, so the prerendered page stays the same for everyone.
	$effect(() => {
		const ua = navigator.userAgent;
		active = oses.find((o) => (o.id === 'windows' ? /Win/ : o.id === 'macos' ? /Mac/ : /Linux|X11/).test(ua)) ?? oses[0];
	});
</script>

<section id="install">
	<div class="wrap sc">
		<div class="sec-head" use:reveal><h2>Install.<span class="soft">One command to flash.</span></h2></div>
		<div class="panel" use:reveal>
			<ol>
				<li>
					<span class="n">1</span>
					<div>
						<p>Connect the board's USB-to-UART port and run the installer (Python 3.12 or newer):</p>
						<div class="tabs" role="tablist" aria-label="Operating system">
							{#each oses as o (o.id)}
								<button type="button" role="tab" id="tab-{o.id}" aria-selected={active.id === o.id} aria-controls="os-panel" tabindex={active.id === o.id ? 0 : -1} onclick={() => (active = o)}>{o.name}</button>
							{/each}
						</div>
						<div id="os-panel" role="tabpanel" aria-labelledby="tab-{active.id}">
							<CodeBlock copyId="flash-cmd"><pre><code id="flash-cmd">{active.cmd}</code></pre></CodeBlock>
						</div>
					</div>
				</li>
				<li>
					<span class="n">2</span>
					<p>Plug the board's native USB port into your KVM's keyboard port.</p>
				</li>
				<li>
					<span class="n">3</span>
					<p>Join the <code>KVMLink-Setup-XXXX</code> Wi-Fi network and follow the setup wizard.</p>
				</li>
			</ol>
		</div>
		<p class="links">
			<a href="{R}/releases/latest" target="_blank" rel="noopener noreferrer">Latest release</a>
			<a href="{resolve('/docs')}/setup">Setup guide</a>
			<a href="{resolve('/docs')}/api">API guide</a>
		</p>
	</div>
</section>

<style>
		.panel { max-width: 720px; margin-inline: auto; }
		.panel :global(pre) { white-space: pre-wrap; overflow-wrap: anywhere; }
	ol { display: grid; gap: 28px; }
	li { display: grid; grid-template-columns: 32px minmax(0, 1fr); gap: 16px; }
	.n { font: 500 15px/1.7 var(--mono); color: var(--muted); }
	li p { color: var(--ink-2); }
	li :global(.code) { margin-top: 14px; }
	code { font: 14px var(--mono); background: var(--card-2); border: 1px solid var(--line); border-radius: 6px; padding: 1px 6px; }
	:global(.code) code { background: none; border: 0; padding: 0; }
	.tabs { display: flex; gap: 4px; margin-top: 14px; padding: 4px; width: fit-content; border-radius: 12px; background: var(--card-2); border: 1px solid var(--line); }
	.tabs button { border: 0; background: none; padding: 6px 14px; border-radius: 9px; font: 500 14px/1.4 var(--sans); color: var(--muted); cursor: pointer; }
	.tabs button[aria-selected='true'] { background: var(--accent-soft); color: var(--accent); }
	.tabs button:focus-visible { outline: 2px solid var(--accent); outline-offset: 1px; }
	.links { display: flex; flex-wrap: wrap; justify-content: center; gap: 8px 28px; margin-top: 28px; }
	.links a { color: var(--accent-ink); text-underline-offset: 3px; }
</style>
