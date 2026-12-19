<script lang="ts">
	let { compact = false }: { compact?: boolean } = $props();
</script>

<div class="term" class:compact>
	<p class="sr-only">
		A terminal running curl to POST /action/pc2 with a bearer API key. The board replies that it sent Select
		PC 2.
	</p>
	<div class="bar">
		<span class="dots" aria-hidden="true"><i></i><i></i><i></i></span><span class="t" aria-hidden="true">Terminal</span><span class="dots"></span>
	</div>
	<pre aria-hidden="true"><span><span class="p">$</span> <span class="c">curl</span> <span class="f">-X POST</span> <span class="u">http://kvmlink.local/action/pc2</span> \
    <span class="f">-H</span> <span class="s">"Authorization: Bearer $KVMLINK_KEY"</span></span>
<span class="o">{`{"ok":true,"action":"pc2","message":"Sent: Select PC 2"}`}</span></pre>
</div>

<style>
	.term { background: rgb(12 12 14 / .55); backdrop-filter: blur(18px); border: 1px solid #2a2a2e; border-radius: 14px; overflow: hidden; box-shadow: 0 24px 48px -20px rgb(0 0 0 / .55); text-align: left; }
	.bar { display: flex; align-items: center; justify-content: space-between; padding: 11px 14px; background: rgb(255 255 255 / .04); border-bottom: 1px solid #2a2a2e; }
	.dots { display: flex; gap: 6px; width: 58px; }
	.dots i { width: 10px; height: 10px; border-radius: 50%; background: #3a3a40; }
	.t { font: 500 12px/1 var(--sans); color: #8a8a92; }
	pre { margin: 0; padding: 18px 20px 20px; font: 13.5px/1.75 var(--mono); color: #e6e6ea; white-space: pre-wrap; overflow-wrap: anywhere; }
	.p { color: #6ee7a0; } .c { color: #f2c46d; } .f { color: #8ab4ff; } .u { color: #e6e6ea; } .s { color: #ff9aa4; } .o { color: #6ee7a0; }
	.compact pre { font-size: 11px; padding: 14px 16px 16px; }
</style>
