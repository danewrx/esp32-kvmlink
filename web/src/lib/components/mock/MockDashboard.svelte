<script lang="ts">
	import Browser from './Browser.svelte';
	import Shell from './Shell.svelte';

	let { crop = false }: { crop?: boolean } = $props();
	// Groups and labels from the TESmart DKS202-M24 profile (firmware/src/kvm/profiles/tesmart_dks202_m24.cpp).
	// Each action is [id, label, prefix, keys]; the firmware taps the prefix twice, then types the keys (kvm/hotkey.cpp).
	const groups: [string, [string, string, string, string[]][]][] = [
		['Switch PC', [
			['pc1', 'Select PC 1', 'Right Ctrl', ['1']],
			['pc2', 'Select PC 2', 'Right Ctrl', ['2']],
			['prev', 'Previous input port', 'Right Ctrl', ['Page Up']],
			['next', 'Next input port', 'Right Ctrl', ['Page Down']]
		]],
		['Monitors', [
			['mon1', 'Keyboard/mouse to monitor 1', 'Right Ctrl', ['←']],
			['mon2', 'Keyboard/mouse to monitor 2', 'Right Ctrl', ['→']],
			['focus', 'Switch keyboard/mouse focus', 'Right Alt', []]
		]],
		['Lighting', [
			['rgb-off', 'Lighting off', 'Right Ctrl', ['L', '0']],
			['rgb-follow', 'Lighting follows KVM indicators', 'Right Ctrl', ['L', '1']],
			['rgb-marquee', 'Lighting marquee', 'Right Ctrl', ['L', '2']],
			['rgb-breath', 'Lighting orange breathing', 'Right Ctrl', ['L', '3']]
		]]
	];

	let sent = $state<{ id: string; label: string; keys: string[]; run: number } | null>(null);
	let timer: ReturnType<typeof setTimeout>;
	function send(id: string, label: string, prefix: string, keys: string[]) {
		sent = { id, label, keys: [prefix, prefix, ...keys], run: (sent?.run ?? 0) + 1 };
		clearTimeout(timer);
		timer = setTimeout(() => (sent = null), 4000);
	}
</script>

<p class="sr-only">
	An interactive copy of the KVMLink dashboard home view. Press an action to see the keys it would type on the KVM.
</p>
<div>
	<Browser {crop}>
		<Shell title="Home" current="home">
			<div class="home">
				<div class="sent" class:show={sent} role="status">
					{#if sent}
						{#key sent.run}
							<span class="sl">Typed on the KVM</span>
							<span class="keys">
								{#each sent.keys as k, i (i)}<kbd style="animation-delay: {i * 260}ms">{k}</kbd>{/each}
							</span>
							<code class="req">POST /action/{sent.id}</code>
							<span class="sr-only">{sent.label}: {sent.keys.join(', ')}</span>
						{/key}
					{/if}
				</div>
				<div class="home-main">
					{#each groups as [name, labels] (name)}
						<section class="group">
							<div class="gh"><span class="gt">{name}</span><span class="count">{labels.length}</span></div>
							<div class="grid">
								{#each labels as [id, label, prefix, keys] (id)}
									<button type="button" class="action-button" onclick={() => send(id, label, prefix, keys)}
										><span class="label">{label}</span><svg class="send" viewBox="0 0 24 24" aria-hidden="true"><path d="M5 12h14m-6-6 6 6-6 6" /></svg></button
									>
								{/each}
							</div>
						</section>
					{/each}
				</div>
				<aside class="stats" aria-hidden="true">
					<span class="st">Stats</span>
					<dl class="status">
						<div><dt><svg class="icon" viewBox="0 0 24 24"><rect x="2" y="5" width="20" height="14" rx="3" /><path d="M6 9h.01M10 9h.01M14 9h.01M18 9h.01M6 12h.01M10 12h.01M14 12h.01M18 12h.01M7 15h10" /></svg>Keyboard</dt><dd><span class="conn">Connected</span></dd></div>
						<div><dt><svg class="icon" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9" /><path d="M3 12h18M12 3a18 18 0 0 1 0 18 18 18 0 0 1 0-18Z" /></svg>Address</dt><dd>192.168.10.31</dd></div>
						<div><dt><svg class="icon" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9" /><path d="M12 7v5l3 2" /></svg>Uptime</dt><dd>3h 12m</dd></div>
						<div><dt><svg class="icon" viewBox="0 0 24 24"><rect x="3" y="4" width="18" height="13" rx="2" /><path d="M8 21h8m-4-4v4" /></svg>KVM</dt><dd>TESmart DKS202-M24</dd></div>
						<div><dt><svg class="icon" viewBox="0 0 24 24"><rect x="6" y="6" width="12" height="12" rx="2" /><path d="M9 2v4m6-4v4M9 18v4m6-4v4M2 9h4m-4 6h4m12-6h4m-4 6h4" /></svg>Version</dt><dd><span class="ver">1.2.0</span></dd></div>
					</dl>
					<figure class="wifi">
						<figcaption><span class="wt"><svg class="icon" viewBox="0 0 24 24"><path d="M2 8a16 16 0 0 1 20 0M5 12a11 11 0 0 1 14 0M8 16a6 6 0 0 1 8 0M12 20h.01" /></svg>Wi-Fi signal</span><span class="sig">-52 dBm</span></figcaption>
						<svg class="chart" viewBox="0 0 240 120">
							<path class="grid-l" d="M30 8h206M30 58h206M30 108h206" />
							<text class="axis" x="0" y="12">-30</text><text class="axis" x="0" y="62">-65</text><text class="axis" x="0" y="112">-100</text>
							<path class="area" d="M30 62L66 58L102 66L138 54L174 60L210 50L236 52V108H30Z" />
							<path class="line" d="M30 62L66 58L102 66L138 54L174 60L210 50L236 52" />
							<circle class="pt" cx="236" cy="52" r="3" />
						</svg>
						<div class="times"><span>10 min ago</span><span>Now</span></div>
					</figure>
					<span class="api"><span><svg class="icon" viewBox="0 0 24 24"><path d="m8 6-6 6 6 6m8-12 6 6-6 6M14 4l-4 16" /></svg>API documentation</span><svg class="icon" viewBox="0 0 24 24"><path d="m9 5 7 7-7 7" /></svg></span>
				</aside>
			</div>
		</Shell>
	</Browser>
</div>

<style>
	.home { position: relative; display: grid; grid-template-columns: minmax(0, 1fr) 30%; gap: 1.5em; align-items: start; }
	.group { margin-bottom: 1em; padding: 1.25em; border: 1px solid var(--line); border-radius: 1em; background: var(--panel); }
	.gh { display: flex; align-items: center; justify-content: space-between; gap: 1em; margin-bottom: 1em; }
	.gt { font-size: 1em; font-weight: 600; }
	.count { padding: .1em .45em; border: 1px solid var(--line); border-radius: 999px; font-size: .7em; opacity: .6; }
	.grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: .65em; }
	.action-button { display: flex; align-items: center; justify-content: space-between; gap: .85em; box-sizing: border-box; min-width: 0; min-height: 4.5em; padding: .85em 1em; border: 1px solid var(--line); border-radius: .75em; background: color-mix(in srgb, var(--text) 3%, var(--panel)); font-size: .85em; line-height: 1.45; }
	.action-button { font: inherit; font-size: .85em; color: inherit; text-align: left; cursor: pointer; transition: border-color .15s, background .15s, transform .1s; }
	.action-button:hover { border-color: color-mix(in srgb, var(--text) 25%, transparent); }
	.action-button:hover .send { opacity: .8; }
	.action-button:active { transform: scale(.98); }
	.action-button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }

	.sent { position: absolute; z-index: 1; top: 0; left: 50%; display: flex; align-items: center; gap: 1em; padding: .75em 1em; border: 1px solid var(--line); border-radius: .9em; background: color-mix(in srgb, var(--panel) 92%, transparent); backdrop-filter: blur(8px); box-shadow: 0 1em 2.5em rgb(0 0 0 / .5); white-space: nowrap; opacity: 0; translate: -50% -.5em; pointer-events: none; transition: opacity .2s, translate .2s; }
	.sent.show { opacity: 1; translate: -50% 0; }
	.sl { font-size: .75em; opacity: .6; }
	.keys { display: flex; gap: .4em; }
	kbd { padding: .3em .6em; border: 1px solid var(--line); border-bottom-width: 3px; border-radius: .45em; background: var(--control); font: 600 .85em var(--mono); animation: press .26s both; }
	@keyframes press { 0% { opacity: .35; } 40% { color: var(--bg); background: var(--accent); border-color: var(--accent); translate: 0 2px; } 100% { opacity: 1; } }
	.req { font: .75em var(--mono); color: var(--accent); }
	@media (prefers-reduced-motion: reduce) { kbd { animation: none; } .sent { transition: none; } }
	.label { font-weight: 500; overflow-wrap: anywhere; }
	.send { flex: none; width: 1.05em; height: 1.05em; max-width: none; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; opacity: .4; }

	.stats { box-sizing: border-box; min-width: 0; padding: 1.25em; border: 1px solid var(--line); border-radius: 1em; background: var(--panel); }
	.st { display: block; margin-bottom: 1.25em; font-weight: 600; }
	.status { margin: 0; }
	.status > div { display: flex; min-width: 0; flex-direction: column; gap: .4em; padding: .85em 0; border-top: 1px solid var(--line); }
	.status > div:first-child { padding-top: 0; border-top: 0; }
	.status > div:last-child { padding-bottom: 0; }
	dt { display: flex; align-items: center; gap: .55em; font-size: .75em; opacity: .6; }
	dt .icon { flex: none; width: 1.3em; height: 1.3em; }
	dd { min-width: 0; margin: 0 0 0 1.55em; font-size: .85em; font-weight: 500; overflow-wrap: anywhere; }
	.icon { max-width: none; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
	.conn { display: inline-flex; align-items: baseline; gap: .4em; padding: .2em .55em; border: 1px solid color-mix(in srgb, currentColor 25%, transparent); border-radius: 999px; font-size: .75em; background: color-mix(in srgb, currentColor 5%, transparent); color: var(--ok); }
	.conn::before { content: ''; flex: none; width: .35em; height: .35em; border-radius: 50%; background: currentColor; }
	.ver { display: inline-block; padding: .15em .45em; border: 1px solid var(--line); border-radius: .4em; background: var(--control); font-size: .75em; }
	.wifi { margin: 1.25em 0 0; padding-top: 1em; border-top: 1px solid var(--line); }
	figcaption { display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: .5em; margin-bottom: .85em; font-size: .75em; }
	.wt { display: inline-flex; align-items: center; gap: .5em; }
	.wt .icon { width: 1.3em; height: 1.3em; opacity: .6; }
	.sig { color: var(--accent); }
	.chart { display: block; width: 100%; height: auto; max-width: none; overflow: visible; }
	.grid-l { fill: none; stroke: var(--line); stroke-dasharray: 3 4; }
	.axis { fill: currentColor; opacity: .45; font: 9px var(--mono); }
	.area { fill: var(--accent); opacity: .1; }
	.line { fill: none; stroke: var(--accent); stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
	.pt { fill: var(--accent); stroke: var(--panel); stroke-width: 1.5; }
	.times { display: flex; justify-content: space-between; gap: .5em; margin-top: .3em; padding-left: 12.5%; font-size: .7em; opacity: .45; }
	.api { display: flex; align-items: center; justify-content: space-between; gap: .75em; margin-top: 1em; padding-top: 1em; border-top: 1px solid var(--line); font-size: .85em; }
	.api > span { display: inline-flex; align-items: center; gap: .55em; }
	.api .icon { flex: none; width: 1.2em; height: 1.2em; }
</style>
