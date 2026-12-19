<script lang="ts">
	import { reveal } from '../reveal';
	import MockDashboard from './mock/MockDashboard.svelte';
	import MockTerminal from './mock/MockTerminal.svelte';
</script>

<section id="top" class="hero">
	<div class="wrap">
		<div class="text">
			<h1>An API for offline KVMs</h1>
			<p class="lead">
				KVMLink turns an ESP32-S3 into a Wi-Fi remote for your USB hotkey KVM switch. Switch computers from a
				browser, a Stream Deck, a launcher or a script.
			</p>
			<div class="btns">
				<a class="btn btn-accent" href="#install"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 4v12m-5-5 5 5 5-5M5 20h14"/></svg>Install</a>
				<a class="btn btn-light" href="https://github.com/danewrx/esp32-kvmlink" target="_blank" rel="noopener noreferrer"><svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M12 .5a11.5 11.5 0 00-3.64 22.41c.58.1.79-.25.79-.56v-2c-3.2.7-3.88-1.37-3.88-1.37-.52-1.33-1.28-1.69-1.28-1.69-1.04-.71.08-.7.08-.7 1.15.08 1.76 1.18 1.76 1.18 1.03 1.76 2.69 1.25 3.35.96.1-.74.4-1.25.73-1.54-2.55-.29-5.24-1.28-5.24-5.69 0-1.26.45-2.28 1.18-3.09-.12-.29-.51-1.46.11-3.04 0 0 .97-.31 3.17 1.18a11 11 0 015.78 0c2.2-1.49 3.17-1.18 3.17-1.18.63 1.58.23 2.75.11 3.04.74.81 1.18 1.83 1.18 3.09 0 4.42-2.69 5.39-5.26 5.68.41.36.78 1.06.78 2.14v3.17c0 .31.21.67.8.56A11.5 11.5 0 0012 .5z"/></svg> View on GitHub</a>
			</div>
		</div>
		<div class="visual" use:reveal>
			<div class="glow"></div>
			<div class="dash"><MockDashboard /></div>
			<div class="float r"><MockTerminal compact /></div>
		</div>
	</div>
</section>

<style>
	.hero { padding-top: clamp(56px, 8vw, 96px); overflow-x: clip; }
	.text { max-width: 760px; margin-inline: auto; text-align: center; }
	.lead { max-width: 600px; margin: 24px auto 0; }
	.btns { display: flex; flex-wrap: wrap; justify-content: center; gap: 12px; margin-top: 36px; }
	.visual { position: relative; max-width: 1000px; margin: clamp(48px, 7vw, 80px) auto 0; }
	.glow { position: absolute; inset: -12% -10%; background: radial-gradient(closest-side, var(--accent-soft), transparent 75%); z-index: -1; }
	.float { position: absolute; z-index: 2; }
	.float.r { right: -28px; bottom: -44px; width: min(46%, 400px); }
	@media (max-width: 900px) {
		.visual { display: grid; gap: 16px; }
		.float { position: static; }
		.float.r { width: 100%; }
	}
</style>
