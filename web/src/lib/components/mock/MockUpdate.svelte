<script lang="ts">
	import Browser from './Browser.svelte';
	import Shell from './Shell.svelte';
</script>

<p class="sr-only">
	The firmware updates card: installed firmware 1.2.0, with buttons to check for and install an update, and a
	note that verified firmware is available.
</p>
<div aria-hidden="true">
	<Browser>
		<Shell title="Settings" current="settings">
			<h2><span>Firmware updates</span></h2>
			<div class="card">
				<div class="heading">
					<div><h3>Installed firmware</h3><p class="muted ver">1.2.0</p></div>
					<div class="actions"><span class="mbtn">Check for updates</span><span class="mbtn accent">Install update</span></div>
				</div>
				<p class="muted status">Verified firmware is available. Version 1.3.0.</p>
				<div class="heading auto">
					<div><h3>Install automatically</h3><p class="muted ver">The board checks periodically and restarts to apply verified updates.</p></div>
					<span class="switch"></span>
				</div>
			</div>
		</Shell>
	</Browser>
</div>

<style>
	h2 { display: flex; align-items: center; gap: .85em; margin: 0 0 1em; font-size: 1.15em; font-weight: 600; }
	h2::after { content: ''; flex: 1; height: 1px; background: var(--line); }
	.card { box-sizing: border-box; padding: 1.5em; border: 1px solid var(--line); border-radius: 1em; background: var(--panel); }
	h3 { margin: 0; font-size: 1em; font-weight: 600; }
	.heading { display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 1em; margin-bottom: .75em; }
	.muted { opacity: .7; }
	.ver { margin: .35em 0 0; font-size: .85em; }
	.actions { display: flex; flex-wrap: wrap; gap: .5em; }
	.mbtn { padding: .5em .8em; border: 1px solid var(--line); border-radius: .75em; background: var(--control); font-size: .85em; }
	.mbtn.accent { border-color: var(--accent); color: var(--accent); background: color-mix(in srgb, var(--accent) 8%, transparent); }
	.status { margin: 0; font-size: .85em; }
	.auto { flex-wrap: nowrap; margin: 1em 0 0; padding-top: 1em; border-top: 1px solid var(--line); }
	.switch { position: relative; flex: none; box-sizing: border-box; width: 3em; height: 1.75em; border: 1px solid var(--line); border-radius: 999px; background: var(--control); }
	.switch::after { content: ''; position: absolute; top: .26em; left: .28em; width: 1.1em; height: 1.1em; border-radius: 50%; background: currentColor; }
</style>
