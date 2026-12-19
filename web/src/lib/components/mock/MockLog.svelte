<script lang="ts">
	import Browser from './Browser.svelte';
	import Shell from './Shell.svelte';
	// Rows as rendered from tpl-log-row in firmware/web/index.html: [time, date, who, client, action, took]
	const rows = [
		['12:33:28 AM', '12/19/2026', 'key: rofi menu', '192.168.10.49', 'rgb-off', '526 ms'],
		['12:27:29 AM', '12/19/2026', 'key: stream deck', '192.168.10.52', 'pc1', '401 ms'],
		['12:12:04 AM', '12/19/2026', 'admin', '192.168.10.20', 'mon2', '388 ms']
	];
</script>

<p class="sr-only">The KVMLink activity log: a table of recent actions with time, source, result and duration.</p>
<div aria-hidden="true">
	<Browser>
		<Shell title="Log" current="log">
			<div class="tools">
				<span class="search"><svg class="icon" viewBox="0 0 24 24"><circle cx="10.5" cy="10.5" r="6.5" /><path d="m16 16 5 5" /></svg><span class="ph">Action, user or IP address</span></span>
				<span class="sel">All results</span>
				<span class="sel">All identities</span>
				<span class="mbtn">Pause updates</span>
				<span class="mbtn"><svg class="icon" viewBox="0 0 24 24"><path d="M20 7v5h-5" /><path d="M4 17v-5h5" /><path d="M6 7a7 7 0 0 1 12-1l2 3M4 15l2 3a7 7 0 0 0 12-1" /></svg>Refresh</span>
			</div>
			<div class="summary"><span class="muted">3 of 3 entries</span><span class="live"><span class="ld"></span>Live</span></div>
			<div class="surface">
				<table>
					<thead><tr><th>Time</th><th>Source</th><th>Action</th><th>Result</th><th>Duration</th></tr></thead>
					<tbody>
						{#each rows as [time, date, who, client, act, took] (time)}
							<tr>
								<td>{time}<span class="sec">{date}</span></td>
								<td>{who}<span class="sec">{client}</span></td>
								<td><span class="action">{act}</span></td>
								<td><span class="code">200</span><span class="sec">ok</span></td>
								<td class="dur">{took}</td>
							</tr>
						{/each}
					</tbody>
				</table>
			</div>
		</Shell>
	</Browser>
</div>

<style>
	.tools { display: flex; flex-wrap: wrap; align-items: center; gap: .65em; }
	.search { position: relative; flex: 1 1 12em; box-sizing: border-box; display: flex; align-items: center; min-height: 2.8em; padding: .55em .95em .55em 2.4em; border: 1px solid var(--line); border-radius: 999px; background: var(--control); font-size: .85em; }
	.search .icon { position: absolute; left: .8em; opacity: .6; }
	.ph { opacity: .55; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
	.sel, .mbtn { display: inline-flex; align-items: center; gap: .5em; box-sizing: border-box; min-height: 2.8em; padding: .55em .95em; border: 1px solid var(--line); border-radius: 999px; background: var(--control); font-size: .85em; white-space: nowrap; }
	.mbtn { min-height: 0; padding: .5em .8em; border-radius: .75em; }
	.icon { width: 1.2em; height: 1.2em; max-width: none; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
	.summary { display: flex; align-items: center; gap: .85em; min-height: 2.5em; margin: .75em 0; font-size: .85em; }
	.muted { opacity: .7; }
	.live { display: inline-flex; align-items: center; gap: .4em; margin-left: auto; font-size: .88em; }
	.ld { width: .4em; height: .4em; border-radius: 50%; background: var(--ok); }
	.surface { overflow: hidden; border: 1px solid var(--line); border-radius: 1em; background: var(--panel); }
	table { width: 100%; border-collapse: collapse; table-layout: fixed; font-size: .85em; }
	th, td { box-sizing: border-box; padding: .9em; border-bottom: 1px solid var(--line); text-align: left; vertical-align: top; }
	th { background: var(--control); font-size: .88em; font-weight: 500; }
	th:nth-child(1) { width: 18%; } th:nth-child(2) { width: 25%; } th:nth-child(3) { width: 18%; } th:nth-child(4) { width: 26%; }
	th:last-child { width: 13%; text-align: right; }
	tbody tr:last-child td { border-bottom: 0; }
	.sec { display: block; margin-top: .35em; font-size: .88em; opacity: .65; overflow-wrap: anywhere; }
	.action { display: inline-block; max-width: 100%; padding: .15em .4em; border: 1px solid var(--line); border-radius: .4em; background: var(--control); overflow-wrap: anywhere; }
	.code { display: inline-block; padding: .15em .5em; border: 1px solid color-mix(in srgb, currentColor 30%, transparent); border-radius: 999px; background: color-mix(in srgb, currentColor 8%, transparent); color: var(--ok); font-size: .88em; }
	.dur { text-align: right; white-space: nowrap; }
</style>
