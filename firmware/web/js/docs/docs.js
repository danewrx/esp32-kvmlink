(async () => {
  const status = document.getElementById('docs-status');
  try {
    const [project, response] = await Promise.all([window.projectReady, fetch('/openapi.json')]);
    if (!response.ok) throw new Error('OpenAPI definition unavailable');
    const spec = await response.json();
    spec.info.title = project.name + ' API';
    document.title = project.name + ' API documentation';
    window.SwaggerUIBundle({
      spec,
      dom_id: '#swagger-ui',
      presets: [window.SwaggerUIBundle.presets.apis],
      layout: 'BaseLayout',
      deepLinking: true,
      filter: true,
      docExpansion: 'list',
      defaultModelsExpandDepth: -1,
      displayRequestDuration: true,
      validatorUrl: null,
      persistAuthorization: false,
      withCredentials: false,
      syntaxHighlight: { activated: false },
      requestInterceptor: (request) => {
        if (new URL(request.url, location.href).origin !== location.origin) {
          throw new Error('API requests must target this device.');
        }
        return request;
      },
    });
    status.hidden = true;
  } catch (error) {
    status.className = 'err';
    status.textContent = 'API documentation could not be loaded. Reload this page or download the OpenAPI definition above.';
  }
})();
