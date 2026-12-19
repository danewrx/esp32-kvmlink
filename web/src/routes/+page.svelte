<script lang="ts">
	import { asset } from '$app/paths';
	import SiteHeader from '../lib/components/SiteHeader.svelte';
	import Hero from '../lib/components/Hero.svelte';
	import Features from '../lib/components/Features.svelte';
	import Automation from '../lib/components/Automation.svelte';
	import Hardware from '../lib/components/Hardware.svelte';
	import Install from '../lib/components/Install.svelte';
	import Faq from '../lib/components/Faq.svelte';
	import Contribute from '../lib/components/Contribute.svelte';
	import SiteFooter from '../lib/components/SiteFooter.svelte';

	const desc =
		'KVMLink turns an ESP32-S3 into a Wi-Fi remote for your USB hotkey KVM switch. Switch computers from a browser, a Stream Deck, a launcher or a script.';
</script>

<svelte:head>
	<title>KVMLink — An API for offline KVMs</title>
	<meta name="description" content={desc} />
	<link rel="icon" type="image/svg+xml" href={asset('kvmlink-mark.svg')} />
	<meta property="og:type" content="website" />
	<meta property="og:title" content="KVMLink" />
	<meta property="og:description" content="An API for offline KVMs" />
	<meta property="og:image" content={asset('kvmlink-social.png')} />
	<meta property="og:image:width" content="1280" />
	<meta property="og:image:height" content="640" />
	<meta name="twitter:card" content="summary_large_image" />
	<meta name="twitter:title" content="KVMLink" />
	<meta name="twitter:description" content="An API for offline KVMs" />
	<meta name="twitter:image" content={asset('kvmlink-social.png')} />
</svelte:head>

<SiteHeader />
<main id="main">
	<Hero />
	<Features />
	<Automation />
	<Hardware />
	<Install />
	<Faq />
	<Contribute />
</main>
<SiteFooter />
