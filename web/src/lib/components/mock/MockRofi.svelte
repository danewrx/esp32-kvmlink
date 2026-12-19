<script lang="ts">
	// Entries are the DKS202-M24 action labels, listed as `rofi -show kvm` builds them from GET /actions.
	const items = [
		'Select PC 1', 'Select PC 2', 'Previous input port', 'Next input port',
		'Keyboard/mouse to monitor 1', 'Keyboard/mouse to monitor 2', 'Switch keyboard/mouse focus',
		'Toggle follow mode', 'Switch USB/audio channel', 'Toggle keyboard/mouse mode',
		'Toggle built-in network card', 'Toggle EDID emulator', 'Toggle mouse wheel switching', 'Toggle buzzer',
		'Lighting off', 'Lighting follows KVM indicators', 'Lighting marquee', 'Lighting orange breathing'
	];
	const modes = ['apps', 'clip', 'calc', 'emoji', 'kvm', 'theme'];
</script>

<p class="sr-only">
	A rofi launcher in its "kvm" mode. It lists every KVM action, such as Select PC 1 and Select PC 2, and runs the one you pick.
</p>
<div class="rofi" aria-hidden="true">
	<div class="prompt"><span class="k">kvm</span><span class="ph">search</span></div>
	<div class="msg">KVM board · 192.168.10.198</div>
	<ul>
		{#each items as item, i (item)}<li class:sel={i === 0}>{item}</li>{/each}
	</ul>
	<div class="modes">
		{#each modes as m (m)}<span class:on={m === 'kvm'}>{m}</span>{/each}
	</div>
</div>

<style>
	.rofi { height: 0; min-height: max(100%, 22em); display: flex; flex-direction: column; box-sizing: border-box; padding: 14px; border: 1px solid #2a2a2e; border-radius: 14px; background: rgb(27 27 30 / .55); backdrop-filter: blur(18px); color: #e6e6ea; font: 15px/1.3 var(--mono); box-shadow: 0 24px 48px -20px rgb(0 0 0 / .55); text-align: left; }
	.prompt { display: flex; gap: 12px; padding: 4px 6px 12px; }
	.k { font-weight: 600; }
	.ph { opacity: .4; }
	.msg { padding: 4px 6px 12px; font-size: 12.5px; opacity: .7; }
	ul { flex: 1; min-height: 0; overflow-y: auto; scrollbar-width: thin; scrollbar-color: #3a3a3f transparent; margin: 0; padding: 0; list-style: none; }
	li { padding: 9px 12px 9px 28px; border-radius: 8px; }
	.sel { background: #3a3a3f; }
	.modes { display: flex; justify-content: space-between; margin-top: 12px; padding-top: 10px; border-top: 1px solid #2a2a2e; font-size: 12px; }
	.modes span { flex: 1; padding: 6px 0; border-radius: 8px; text-align: center; opacity: .45; }
	.modes .on { background: #3a3a3f; opacity: 1; }
</style>
