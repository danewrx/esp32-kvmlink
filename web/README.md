# KVMLink website

The website and documentation for KVMLink, at [kvmlink.dane.gg](https://kvmlink.dane.gg). It is a SvelteKit (Svelte 5) app using `adapter-node`. Pages are prerendered, and the install scripts are served at request time.

```sh
npm install
npm run dev      # local dev server
npm run check    # type check
npm run build    # production build in web/build
node build       # run the built server on port 3000
```

## How it fits together

- **Landing page:** `src/routes/+page.svelte` and `src/lib/components/`. The dashboard, log, update, API key, rofi and terminal mockups in `src/lib/components/mock/` are copies of the real dashboard styles and don't update on their own.
- **Docs (`/docs`):** generated at build time from the markdown files in the repository root and subfolders. The page list is `src/lib/docs-meta.ts` and the rendering is `src/lib/server/docs.ts`. Edit the markdown files, not the site.
- **Installers:** `/install` and `/install.ps1` return the `install.sh` and `install.ps1` files from the repository root.
- **Site address:** set in `src/lib/site.ts`, and used for the social preview image, canonical link and sitemap.

## Docker

The build needs files outside `web/`, so the build context is the repository root.

```sh
docker build -f web/Dockerfile -t kvmlink-web .
docker run -p 8080:3000 kvmlink-web
```

`docker-compose.yml` runs the published image, `ghcr.io/danewrx/kvmlink-web:latest`, on port 8080. It is built and pushed by `.github/workflows/web-image.yml`. The container serves plain HTTP, so put a reverse proxy in front of it for HTTPS.

Pass `--build-arg BASE_PATH=/some-path` to build for a sub-path.
