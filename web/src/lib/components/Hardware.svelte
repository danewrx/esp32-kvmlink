<script lang="ts">
	import { asset } from '$app/paths';
	import { reveal } from '../reveal';

	const groups = [
		{
			title: 'Boards',
			items: [
				{
					name: 'Espressif ESP32-S3-DevKitC-1-N16R8', image: 'esp32-s3-devkitc-1.jpg', alt: 'Espressif ESP32-S3-DevKitC-1 development board',
					desc: '', chips: ['16 MB flash', '8 MB PSRAM', '2.4 GHz Wi-Fi']
				}
			]
		},
		{
			title: 'KVM switches',
			items: [
				{
					name: 'TESmart DKS202-M24', image: 'dks202-m24.jpg', alt: 'TESmart DKS202-M24 KVM switch',
					desc: '2 PCs, 2 monitors · DisplayPort 1.4', chips: ['Built-in profile']
				},
				{
					name: 'TESmart DKS203-M24', image: 'dks203-m24.jpg', alt: 'TESmart DKS203-M24 KVM switch',
					desc: '2 PCs, 3 monitors · DisplayPort 1.4', chips: ['Catalogue profile']
				}
			]
		}
	];
</script>

<section id="hardware">
	<div class="wrap sc">
		<div class="sec-head" use:reveal><h2>Supported hardware.<span class="soft">So far.</span></h2></div>
		{#each groups as g (g.title)}
			<div class="group" use:reveal>
				<h3 class="sub">{g.title}</h3>
				<div class="grid">
					{#each g.items as it (it.name)}
						<article>
							<img src={asset(it.image as Parameters<typeof asset>[0])} alt={it.alt} loading="lazy" />
							<h3>{it.name}</h3>
							{#if it.desc}<p>{it.desc}</p>{/if}
							<ul class="chips">{#each it.chips as c (c)}<li>{c}</li>{/each}</ul>
						</article>
					{/each}
				</div>
			</div>
		{/each}
		<p class="note">
			<a href="https://github.com/danewrx/esp32-kvmlink/blob/main/catalog/README.md" target="_blank" rel="noopener noreferrer"
				>Any hotkey-capable KVM can work with a custom profile.</a
			>
		</p>
	</div>
</section>

<style>
	.sub { font-size: 16px; letter-spacing: -.02em; margin: 0 0 12px; }
	.group + .group { margin-top: 40px; }
	.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(min(100%, 260px), 1fr)); gap: 16px; }
	article { background: rgb(255 255 255 / .03); border-radius: 16px; padding: 16px; display: flex; flex-direction: column; border: 1px solid var(--line); }
	img { width: 100%; aspect-ratio: 16 / 11; object-fit: contain; background: #fff; border-radius: 10px; padding: 8px; margin-bottom: 14px; }
	article h3 { font-size: 16px; }
	article p { color: var(--muted); margin-top: 6px; }
	.chips { display: flex; flex-wrap: wrap; gap: 8px; margin-top: auto; padding-top: 14px; }
	.chips li { font-size: 13px; font-weight: 500; padding: 5px 12px; border-radius: 999px; background: var(--card-2); border: 1px solid var(--line); color: var(--ink-2); }
	.note { text-align: center; margin-top: 28px; }
	.note a { color: var(--accent-ink); text-underline-offset: 3px; }
</style>
