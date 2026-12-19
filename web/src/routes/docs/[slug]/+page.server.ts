import { error } from '@sveltejs/kit';
import { DOCS } from '../../../lib/docs-meta';
import { render } from '../../../lib/server/docs';
import type { EntryGenerator, PageServerLoad } from './$types';

export const entries: EntryGenerator = () => DOCS.map((d) => ({ slug: d.slug }));

export const load: PageServerLoad = ({ params }) => {
	const doc = render(params.slug);
	if (!doc) error(404, 'Page not found');
	return { doc };
};
