import type { Action } from 'svelte/action';

export const reveal: Action<HTMLElement> = (node) => {
	const reduce = matchMedia('(prefers-reduced-motion: reduce)').matches;
	if (reduce || !('IntersectionObserver' in window)) {
		node.classList.add('is-visible');
		return;
	}
	const io = new IntersectionObserver(
		(es) =>
			es.forEach((e) => {
				if (e.isIntersecting) {
					e.target.classList.add('is-visible');
					io.unobserve(e.target);
				}
			}),
		{ threshold: 0.1 }
	);
	io.observe(node);
	return { destroy: () => io.disconnect() };
};
