/** Copies the text of element `id`; resolves true on success. */
export async function copyFrom(id: string): Promise<boolean> {
	try {
		await navigator.clipboard.writeText(document.getElementById(id)?.textContent?.trim() ?? '');
		return true;
	} catch {
		return false;
	}
}
