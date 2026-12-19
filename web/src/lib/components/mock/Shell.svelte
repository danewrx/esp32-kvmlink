<script lang="ts">
	import type { Snippet } from 'svelte';

	// Dashboard chrome (sidebar + top bar) copied from firmware/web/index.html and css/pages/dashboard.css, dark theme, red accent.
	let { title, current, children }: { title: string; current: 'home' | 'log' | 'settings'; children: Snippet } = $props();
	const gid = $props.id();
</script>

<div class="dash">
	<nav class="sidebar">
		<div>
			<span class="brand"
				><span class="nav-logo"
					><svg class="logo-cap" viewBox="0 0 73.31 64"
						><defs
							>{#each ['top', 'dish', 'lit', 'shade'] as n (n)}<linearGradient id="{gid}-{n}" x1="0" y1="0" x2="0" y2="1"
									><stop offset="0" class="cap-{n}-0" /><stop offset="1" class="cap-{n}-1" /></linearGradient
								>{/each}</defs
						><g stroke-width="2.4" stroke-linejoin="round"
							><path fill="url(#{gid}-shade)" stroke="url(#{gid}-shade)" d="M62.18 25.27L30.76 40.31L28.47 62.8L72.11 41.91Z" /><path fill="url(#{gid}-lit)" stroke="url(#{gid}-lit)" d="M30.76 40.31L11.13 16.24L1.2 29.37L28.47 62.8Z" /><path fill="url(#{gid}-top)" stroke="url(#{gid}-top)" d="M11.13 16.24L42.55 1.2L62.18 25.27L30.76 40.31Z" /><path fill="url(#{gid}-dish)" stroke="url(#{gid}-dish)" stroke-width="1" d="M16.74 17.23L41.25 5.5L56.57 24.28L32.06 36.01Z" /></g
						><path class="cap-legend" transform="matrix(21.820 -10.445 13.635 16.715 36.655 20.755)" fill="none" stroke-width="0.12" stroke-linecap="round" stroke-linejoin="round" d="M-0.17 -0.28V0.28M0.19 -0.28L-0.17 0.06M-0.05 -0.05L0.2 0.28" /></svg
				></span></span
			>
			<ul>
				<li><span class="nav-item" class:cur={current === 'home'}><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><path d="m3 11 9-8 9 8" /><path d="M5 10v10h14V10" /><path d="M10 20v-6h4v6" /></svg></span><span>Home</span></span></li>
				<li><span class="nav-item" class:cur={current === 'log'}><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><path d="M8 6h13" /><path d="M8 12h13" /><path d="M8 18h13" /><path d="M3 6h.01" /><path d="M3 12h.01" /><path d="M3 18h.01" /></svg></span><span>Log</span></span></li>
			</ul>
		</div>
		<ul>
			<li><span class="nav-item"><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><path d="M4 9h16v12H4z" /><path d="m3 9 2-6h14l2 6" /><path d="M9 21v-7h6v7" /></svg></span><span>Catalogue</span></span></li>
			<li><span class="nav-item" class:cur={current === 'settings'}><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><path d="M4 7h16M4 17h16" /><circle cx="9" cy="7" r="3" /><circle cx="15" cy="17" r="3" /></svg></span><span>Settings</span></span></li>
			<li><span class="nav-item"><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><circle cx="12" cy="8" r="4" /><path d="M4 21c0-4 3.6-7 8-7s8 3 8 7" /></svg></span><span>Account</span></span></li>
			<li><span class="nav-item"><span class="nav-icon"><svg class="icon" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9" /><path d="M12 11v6M12 7h.01" /></svg></span><span>About</span></span></li>
		</ul>
	</nav>
	<div class="content">
		<header class="topbar">
			<span class="title">{title}</span>
			<span class="pill kvm">TESmart DKS202-M24<svg class="icon chev" viewBox="0 0 24 24"><path d="m6 9 6 6 6-6" /></svg></span>
			<span class="pills"><span class="pill on"><span class="dot"></span>Keyboard connected</span></span>
		</header>
		<main>{@render children()}</main>
	</div>
</div>

<style>
	.dash {
		--bg: #000; --text: #ddd; --control: #202020; --panel: #111;
		--line: color-mix(in srgb, #ddd 10%, transparent);
		--ok: #86d49a; --err: #ff9c97; --accent: #f0a0a5;
		--mono: ui-monospace, 'DejaVu Sans Mono', 'Cascadia Mono', Consolas, monospace;
		display: flex; height: 38em; overflow: hidden; background: var(--bg); color: var(--text);
		font: 1em/1.5 var(--mono); text-align: left;
	}
	.sidebar { flex: none; width: 6em; box-sizing: border-box; padding: .5em; display: flex; flex-direction: column; justify-content: space-between; gap: 1.25em; overflow: hidden; border-right: 1px solid var(--line); line-height: 1.3; }
	.sidebar ul { margin: 0; padding: 0; list-style: none; display: flex; flex-direction: column; gap: .35em; }
	.brand { display: block; margin-bottom: .75em; padding: .5em 0 1em; border-bottom: 1px solid var(--line); font-size: 1.3em; font-weight: 700; line-height: 1; }
	.nav-logo { display: flex; justify-content: center; }
	.logo-cap { height: 2.6em; width: auto; max-width: none; }
	.nav-item { box-sizing: border-box; width: 100%; display: flex; flex-direction: column; align-items: center; gap: .55em; padding: .55em .2em; border-radius: .65em; font-size: .7em; text-align: center; opacity: .85; }
	.nav-item.cur { background: var(--control); color: var(--accent); opacity: 1; }
	.nav-icon { flex: none; display: flex; align-items: center; justify-content: center; width: 2.4em; height: 2.4em; border-radius: .5em; background: color-mix(in srgb, #ddd 10%, transparent); }
	.nav-item.cur .nav-icon { background: color-mix(in srgb, var(--accent) 15%, transparent); }
	.icon { width: 1.3em; height: 1.3em; max-width: none; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
	.content { flex: 1; min-width: 0; }
	.topbar { display: flex; align-items: center; justify-content: space-between; gap: .75em; padding: 1.1em 1.5em; border-bottom: 1px solid var(--line); }
	.title { font-size: 1.15em; font-weight: 600; }
	.pills { display: flex; justify-content: flex-end; gap: .5em; }
	.pill { display: inline-flex; align-items: center; gap: .45em; padding: .25em .75em; border: 1px solid var(--line); border-radius: 999px; background: var(--panel); font-size: .75em; white-space: nowrap; }
	.pill.kvm { padding: .4em .8em; gap: .65em; font-size: .85em; }
	.chev { width: 1em; height: 1em; }
	.dot { width: .55em; height: .55em; border-radius: 50%; background: var(--err); }
	.on .dot { background: var(--ok); }
	main { padding: 1.25em; }

	/* keycap shades keep the accent hue at fixed lightness (base.css) */
	.cap-top-0 { stop-color: oklch(from var(--accent) .777 min(.106, c * 1.6) h); } .cap-top-1 { stop-color: oklch(from var(--accent) .647 min(.148, c * 1.6) h); }
	.cap-dish-0 { stop-color: oklch(from var(--accent) .625 min(.154, c * 1.6) h); } .cap-dish-1 { stop-color: oklch(from var(--accent) .736 min(.122, c * 1.6) h); }
	.cap-lit-0 { stop-color: oklch(from var(--accent) .593 min(.154, c * 1.6) h); } .cap-lit-1 { stop-color: oklch(from var(--accent) .515 min(.138, c * 1.6) h); }
	.cap-shade-0 { stop-color: oklch(from var(--accent) .458 min(.133, c * 1.6) h); } .cap-shade-1 { stop-color: oklch(from var(--accent) .364 min(.109, c * 1.6) h); }
	.cap-legend { stroke: oklch(from var(--accent) .978 .011 h); }
</style>
