<script lang="ts">
	// Rows as rendered from tpl-key-row (firmware/web/index.html), values shaped like tools/web/dev-server.py's seed keys.
	const keys = [
		['rofi menu', 'Switch PC, Read log', '12/19/2026', '12:23:28 AM'],
		['stream deck', 'All actions', 'Not since restart', '']
	];
</script>

<p class="sr-only">The API keys card: two scoped keys, "rofi menu" and "stream deck", each with a revoke button.</p>
<div class="kwrap" aria-hidden="true">
	<div class="card">
		<div class="heading">
			<span class="h2">API keys</span>
			<span class="hb">
				<span class="mbtn sq"><svg class="icon" viewBox="0 0 24 24"><path d="M20 7v5h-5" /><path d="M4 17v-5h5" /><path d="M6 7a7 7 0 0 1 12-1l2 3M4 15l2 3a7 7 0 0 0 12-1" /></svg></span>
				<span class="mbtn accent"><svg class="icon" viewBox="0 0 24 24"><path d="M12 5v14M5 12h14" /></svg>Add key</span>
			</span>
		</div>
		<p class="desc">Keys let scripts and other tools run actions without your password. Each key only gets the scopes you choose.</p>
		<div class="tw">
			<table>
				<thead><tr><th>Key</th><th>Access</th><th>Last used</th><th>Status</th></tr></thead>
				<tbody>
					{#each keys as [name, access, used, at] (name)}
						<tr>
							<td><strong>{name}</strong></td>
							<td>{access}</td>
							<td class="date" class:muted={!at}>{used}{#if at}<span class="sec">{at}</span>{/if}</td>
							<td>
								<div class="actions">
									<span class="state">Ready</span>
									<span class="mbtn danger"><svg class="icon" viewBox="0 0 24 24"><path d="M3 6h18M9 6V3h6v3M5 6l1 15h12l1-15M10 10v7m4-7v7" /></svg>Revoke</span>
								</div>
							</td>
						</tr>
					{/each}
				</tbody>
			</table>
		</div>
	</div>
</div>

<style>
	/* The card is not in a browser frame, so it scales with its own width: 14px (the dashboard's size) at full width. */
	.kwrap { container-type: inline-size; }
	.card {
		--text: #ddd; --control: #202020; --panel: #111; --line: color-mix(in srgb, #ddd 10%, transparent);
		--ok: #86d49a; --err: #ff9c97; --accent: #f0a0a5;
		box-sizing: border-box; padding: 1.5em; border: 1px solid var(--line); border-radius: 1em; background: rgb(17 17 17 / .55); backdrop-filter: blur(18px); color: var(--text);
		font: clamp(9px, 2.6cqw, 14px) / 1.5 ui-monospace, 'DejaVu Sans Mono', 'Cascadia Mono', Consolas, monospace; text-align: left;
		box-shadow: 0 24px 48px -20px rgb(0 0 0 / .6);
	}
	.heading { display: flex; align-items: center; justify-content: space-between; gap: 1em; margin-bottom: .75em; }
	.h2 { font-size: 1em; font-weight: 600; }
	.hb { display: flex; align-items: center; gap: .5em; }
	.mbtn { display: inline-flex; align-items: center; justify-content: center; gap: .35em; padding: .5em .8em; border: 1px solid var(--line); border-radius: .75em; background: var(--control); font-size: .85em; white-space: nowrap; }
	.mbtn.sq { padding: .5em; }
	.mbtn.accent { border-color: var(--accent); color: var(--accent); background: color-mix(in srgb, var(--accent) 8%, transparent); }
	.mbtn.danger { padding: .35em .5em; border-radius: .5em; border-color: color-mix(in srgb, var(--err) 35%, transparent); color: var(--err); background: color-mix(in srgb, var(--err) 6%, transparent); font-size: .75em; }
	.icon { flex: none; width: 1.2em; height: 1.2em; max-width: none; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
	.danger .icon { width: .85em; height: .85em; }
	.desc { margin: 0 0 1em; font-size: .85em; line-height: 1.65; opacity: .7; }
	.tw { overflow: hidden; border: 1px solid var(--line); border-radius: .75em; }
	table { width: 100%; table-layout: fixed; border-collapse: collapse; font-size: .85em; line-height: 1.6; }
	th, td { box-sizing: border-box; padding: 1em .55em; border-bottom: 1px solid var(--line); text-align: left; vertical-align: middle; overflow-wrap: anywhere; }
	th { padding-top: .7em; padding-bottom: .7em; background: var(--control); color: color-mix(in srgb, var(--text) 65%, var(--control)); font-size: .88em; font-weight: 500; }
	th:nth-child(1) { width: 24%; } th:nth-child(2) { width: 28%; } th:nth-child(3) { width: 22%; } th:last-child { width: 26%; }
	th:last-child, td:last-child { text-align: right; padding-right: .8em; }
	th:first-child, td:first-child { padding-left: .8em; }
	tbody tr:last-child td { border-bottom: 0; }
	strong { display: block; font-weight: 600; }
	.date { font-size: .88em; }
	.date.muted { opacity: .7; }
	.sec { display: block; margin-top: .2em; font-size: .8em; opacity: .6; }
	.actions { display: flex; flex-direction: column; align-items: flex-end; gap: .35em; }
	.state { display: inline-flex; align-items: baseline; gap: .35em; color: var(--ok); font-size: .8em; }
	.state::before { content: ''; flex: none; width: .35em; height: .35em; border-radius: 50%; background: currentColor; }
</style>
