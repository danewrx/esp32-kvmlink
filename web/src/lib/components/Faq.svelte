<script lang="ts">
	import { reveal } from '../reveal';
	const qa = [
		['Does it need the internet?', 'No. The dashboard and API run on the board and work on your local network. Only catalogue downloads and firmware update checks use the internet.'],
		['Will it work with my KVM?', 'If your KVM switches inputs with keyboard hotkeys, it can work with a profile. Two TESmart models are supported today, and you can write a profile for others.'],
		['Do I need to install anything on my computers?', 'No. The KVM sees the board as an ordinary USB keyboard.'],
		['Is it secure?', 'Access needs a password or a scoped API key, sign-ins are rate limited, and firmware updates are signed and verified before install.'],
		['Is it free?', 'Yes. KVMLink is free and open source under the MIT licence. You only need an ESP32-S3 board.']
	];
</script>

<section id="faq">
	<div class="wrap sc">
		<div class="sec-head" use:reveal><h2>Questions.<span class="soft">Answered.</span></h2></div>
		<div class="list" use:reveal>
			{#each qa as [q, a] (q)}
				<details>
					<summary>{q}<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M6 9l6 6 6-6" /></svg></summary>
					<p>{a}</p>
				</details>
			{/each}
		</div>
	</div>
</section>

<style>
	.list { max-width: 760px; margin-inline: auto; border-top: 1px solid var(--line); }
	details { border-bottom: 1px solid var(--line); }
	summary { display: flex; justify-content: space-between; align-items: center; gap: 16px; padding: 22px 0; font-size: 16px; font-weight: 600; cursor: pointer; list-style: none; }
	summary::-webkit-details-marker { display: none; }
	summary svg { flex: none; width: 20px; height: 20px; color: var(--muted); transition: transform .3s var(--ease); }
	details[open] summary svg { transform: rotate(180deg); }
	details p { color: var(--muted); padding: 0 40px 24px 0; }
</style>
