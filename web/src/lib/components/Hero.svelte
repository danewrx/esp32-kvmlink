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
				<a class="btn btn-accent" href="#install">Install</a>
				<a class="btn btn-light" href="https://github.com/danewrx/esp32-kvmlink" target="_blank" rel="noopener noreferrer">View on GitHub</a>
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
