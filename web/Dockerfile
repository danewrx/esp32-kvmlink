# KVMLink website: builds the site with the Node adapter and runs the resulting server.
# The build context is the repository root, because the docs pages and the installers are generated from files outside web/:
#   docker build -f web/Dockerfile -t kvmlink-web .
FROM docker.io/library/node:22-alpine AS build
WORKDIR /repo/web

COPY web/package.json web/package-lock.json ./
RUN npm ci

COPY web/ ./
# Source files for the docs pages (web/src/lib/server/docs.ts) and the install scripts (web/src/routes/install*).
COPY README.md CONTRIBUTING.md install.sh install.ps1 /repo/
COPY api/README.md /repo/api/
COPY catalog/README.md /repo/catalog/
COPY docs/firmware-releases.md /repo/docs/
COPY firmware/README.md /repo/firmware/
# Set when the site is served from a sub-path, for example /kvmlink.
ARG BASE_PATH=""
ENV BASE_PATH=$BASE_PATH
RUN npm run build

# Dependencies are bundled by the build (they are devDependencies), so the server needs no node_modules.
FROM docker.io/library/node:22-alpine
WORKDIR /app
ENV NODE_ENV=production PORT=3000
COPY web/package.json ./
COPY --from=build /repo/web/build ./build
USER node
EXPOSE 3000
HEALTHCHECK CMD wget -qO /dev/null http://127.0.0.1:3000/ || exit 1
CMD ["node", "build"]
