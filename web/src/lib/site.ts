// Where the site is hosted. Used for absolute URLs (social previews, canonical link, sitemap) and the install commands.
export const SITE = 'https://kvmlink.dane.gg';

// Where the KVM catalogue is published. The website serves it at /catalog/ by fetching these files, so a change merged to main
// reaches boards without rebuilding the site.
export const CATALOG_SOURCE = 'https://raw.githubusercontent.com/danewrx/esp32-kvmlink/main/catalog/';
