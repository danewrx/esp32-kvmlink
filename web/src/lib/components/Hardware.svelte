<script lang="ts">
	import { asset } from '$app/paths';
	import { reveal } from '../reveal';
</script>

<section id="hardware">
	<div class="wrap">
		<div class="sec-head" use:reveal><h2>Supported hardware.<span class="soft">So far.</span></h2></div>
		<h3 class="sub" use:reveal>Boards</h3>
		<div class="grid one" use:reveal>
			<article class="board">
				<img src={asset('esp32-s3-devkitc-1.jpg')} alt="Espressif ESP32-S3-DevKitC-1 development board" loading="lazy" />
				<h3>Espressif ESP32-S3-DevKitC-1-N16R8</h3>
				<ul class="chips"><li>16 MB flash</li><li>8 MB PSRAM</li><li>2.4 GHz Wi-Fi</li></ul>
			</article>
		</div>
		<h3 class="sub" use:reveal>KVM switches</h3>
		<div class="grid two" use:reveal>
			<article>
				<img src={asset('dks202-m24.jpg')} alt="TESmart DKS202-M24 KVM switch" loading="lazy" />
				<h3>TESmart DKS202-M24</h3>
				<p>2 PCs, 2 monitors · DisplayPort 1.4</p>
				<ul class="chips"><li>Built-in profile</li></ul>
			</article>
			<article>
				<img src={asset('dks203-m24.jpg')} alt="TESmart DKS203-M24 KVM switch" loading="lazy" />
				<h3>TESmart DKS203-M24</h3>
				<p>2 PCs, 3 monitors · DisplayPort 1.4</p>
				<ul class="chips"><li>Catalogue profile</li></ul>
			</article>
		</div>
		<p class="note">
			<a href="https://github.com/danewrx/esp32-kvmlink/blob/main/catalog/README.md" target="_blank" rel="noopener noreferrer"
				>Any hotkey-capable KVM can work with a custom profile.</a
			>
		</p>
	</div>
</section>

<style>
	.sub { font-size: 20px; letter-spacing: -.02em; margin: 48px 0 16px; }
	.grid { display: grid; gap: 20px; }
	.one { grid-template-columns: repeat(2, 1fr); }
	.two { grid-template-columns: repeat(2, 1fr); }
	article { background: var(--card); border-radius: 16px; padding: 28px; display: flex; flex-direction: column; border: 1px solid var(--line); }
	img { width: 100%; aspect-ratio: 4 / 3; object-fit: contain; background: #fff; border-radius: 10px; padding: 8px; margin-bottom: 20px; }
	article p { color: var(--muted); margin-top: 6px; }
	.chips { display: flex; flex-wrap: wrap; gap: 8px; margin-top: auto; padding-top: 20px; }
	.chips li { font-size: 13px; font-weight: 500; padding: 5px 12px; border-radius: 999px; background: var(--card-2); border: 1px solid var(--line); color: var(--ink-2); }
	.note { text-align: center; margin-top: 28px; }
	.note a { color: var(--accent-ink); text-underline-offset: 3px; }
	@media (max-width: 860px) { .one, .two { grid-template-columns: 1fr; } }
</style>
