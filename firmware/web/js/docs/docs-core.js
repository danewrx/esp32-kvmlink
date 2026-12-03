(() => {
  const resolve = (spec, source = {}) => {
    if (!source.$ref) return source;
    if (!source.$ref.startsWith('#/')) throw new Error('Only local schema references are supported.');
    return source.$ref.slice(2).split('/').reduce((value, key) => value[key.replaceAll('~1', '/').replaceAll('~0', '~')], spec);
  };
  const typeOf = (spec, source) => {
    const schema = resolve(spec, source);
    if (schema.type === 'array') return typeOf(spec, schema.items || {}) + '[]';
    if (schema.type) return Array.isArray(schema.type) ? schema.type.join(' | ') : schema.type;
    if (schema.const !== undefined) return Number.isInteger(schema.const) ? 'integer' : typeof schema.const;
    if (schema.anyOf || schema.oneOf) return [...new Set((schema.anyOf || schema.oneOf).map((item) => typeOf(spec, item)))].join(' | ');
    return 'object';
  };
  const constraints = (spec, source, depth = 0) => {
    if (depth > 5) return [];
    const schema = resolve(spec, source);
    const rules = [];
    const range = (label, min, max, unit = '') => {
      if (min !== undefined && max !== undefined) rules.push(label + ': ' + (min === max ? min : min + '–' + max) + unit + '.');
      else if (min !== undefined) rules.push(label + ': at least ' + min + unit + '.');
      else if (max !== undefined) rules.push(label + ': at most ' + max + unit + '.');
    };
    const hasBytes = schema['x-minBytes'] !== undefined || schema['x-maxBytes'] !== undefined;
    if (!hasBytes || (schema.maxLength !== undefined && schema.maxLength !== schema['x-maxBytes'])) range('Length', schema.minLength, schema.maxLength, ' characters');
    range('UTF-8 length', schema['x-minBytes'], schema['x-maxBytes'], ' bytes');
    range('Value', schema.minimum, schema.maximum);
    range('Items', schema.minItems, schema.maxItems);
    if (schema.exclusiveMinimum !== undefined) rules.push('Value must exceed ' + schema.exclusiveMinimum + '.');
    if (schema.exclusiveMaximum !== undefined) rules.push('Value must be below ' + schema.exclusiveMaximum + '.');
    if (schema.multipleOf !== undefined) rules.push('Multiple of ' + schema.multipleOf + '.');
    if (schema.const !== undefined) rules.push('Must equal ' + JSON.stringify(schema.const) + '.');
    if (schema.enum) rules.push('Allowed values: ' + schema.enum.map((value) => JSON.stringify(value)).join(', ') + '.');
    if (schema.not?.const !== undefined) rules.push('Must not equal ' + JSON.stringify(schema.not.const) + '.');
    if (schema.pattern) rules.push('Pattern: ' + schema.pattern);
    if (schema.format) rules.push('Format: ' + schema.format + '.');
    if (schema.default !== undefined) rules.push('Default: ' + JSON.stringify(schema.default) + '.');
    if (schema.uniqueItems) rules.push('Items must be unique.');
    if (schema['x-required-when']) rules.push('Required when ' + schema['x-required-when'] + '.');
    const alternatives = schema.anyOf || schema.oneOf;
    if (alternatives) rules.push((schema.oneOf ? 'Exactly one of: ' : 'One of: ') + alternatives.map((item) => constraints(spec, item, depth + 1).join(' ') || typeOf(spec, item)).join(' OR '));
    return [...new Set([...rules, ...(schema['x-requirements'] || [])])];
  };
  const operations = (spec) => Object.entries(spec.paths).flatMap(([path, item]) =>
    Object.entries(item).filter(([method]) => ['get', 'post', 'put', 'delete', 'patch', 'head', 'options'].includes(method)).map(([method, operation]) => {
      const fields = [...(item.parameters || []), ...(operation.parameters || [])].map((source) => {
        const parameter = resolve(spec, source);
        return { ...parameter, schema: resolve(spec, parameter.schema || {}), key: parameter.in + ':' + parameter.name };
      });
      const body = resolve(spec, operation.requestBody || {});
      const contentType = Object.keys(body.content || {})[0] || '';
      let bodySchema;
      if (contentType) {
        if (contentType !== 'application/x-www-form-urlencoded') throw new Error('Unsupported request content type: ' + contentType);
        const schema = resolve(spec, body.content[contentType].schema);
        bodySchema = schema;
        Object.entries(schema.properties || {}).forEach(([name, property]) => {
          const field = resolve(spec, property);
          fields.push({ name, key: 'body:' + name, in: 'body', schema: field, required: (schema.required || []).includes(name), description: field.description || '' });
        });
      }
      return { ...operation, path, method: method.toUpperCase(), category: operation.tags?.[0] || 'Other', security: operation.security ?? spec.security ?? [], fields, contentType, bodySchema, requirements: [...new Set([...(operation['x-requirements'] || []), ...(bodySchema?.['x-requirements'] || [])])] };
    }),
  );
  const acceptsToken = (operation) => operation.security.some((option) => Object.keys(option).length);
  const authLabel = (operation) => {
    if (operation.path.startsWith('/setup/api/')) return 'Setup network';
    if (!acceptsToken(operation)) return 'Public';
    if (operation['x-admin-session']) return 'Administrator session';
    if (operation.security.some((option) => !Object.keys(option).length)) return 'Token optional';
    if (operation.security.every((option) => Object.keys(option).every((key) => key === 'SessionBearer'))) return 'Session token';
    return 'Session or API key';
  };
  const secret = (field) => field.schema.writeOnly || field.schema.format === 'password';
  const buildRequest = (operation, values, token = '', redact = false) => {
    let path = operation.path;
    const query = new URLSearchParams();
    const body = new URLSearchParams();
    const headers = {};
    operation.fields.forEach((field) => {
      const value = String(values[field.key] ?? '');
      if (field.in === 'path') {
        if (!value) throw new Error('Enter a value for ' + field.name + '.');
        path = path.replaceAll('{' + field.name + '}', encodeURIComponent(value));
      } else if (value || field.required) {
        const input = redact && secret(field) ? 'YOUR_PASSWORD' : value;
        if (field.in === 'header') headers[field.name] = input;
        else (field.in === 'query' ? query : body).append(field.name, input);
      }
    });
    if (!path.startsWith('/') || path.startsWith('//') || /[{}]/.test(path)) throw new Error('Invalid API path.');
    if (token && acceptsToken(operation)) headers.Authorization = 'Bearer ' + (redact ? 'YOUR_TOKEN' : token);
    if (operation.contentType) headers['Content-Type'] = operation.contentType;
    return { path: path + (query.size ? '?' + query : ''), method: operation.method, headers, body: operation.contentType ? body.toString() : undefined };
  };
  const quote = (value) => "'" + String(value).replaceAll("'", "'\\''") + "'";
  const curl = (operation, values, origin) => {
    const request = buildRequest(operation, values, acceptsToken(operation) ? 'YOUR_TOKEN' : '', true);
    const lines = ['curl -X ' + request.method + ' ' + quote(origin + request.path)];
    Object.entries(request.headers).forEach(([key, value]) => lines.push('  -H ' + quote(key + ': ' + value)));
    if (request.body !== undefined) lines.push('  --data-raw ' + quote(request.body));
    return lines.join(' \\\n');
  };
  const send = async (request, { signal, fetcher = globalThis.fetch } = {}) => {
    const response = await fetcher(request.path, { method: request.method, headers: request.headers, body: request.body, signal, credentials: 'omit', redirect: 'error', cache: 'no-store' });
    const raw = await response.text();
    let body = raw || 'No response body.';
    try { body = JSON.stringify(JSON.parse(raw), null, 2); } catch (error) { /* Preserve text and empty responses. */ }
    return { ok: response.ok, status: response.status, body, headers: [...response.headers].map(([key, value]) => key + ': ' + value).join('\n') };
  };
  const example = (spec, source, depth = 0) => {
    if (depth > 5) return null;
    const schema = resolve(spec, source);
    if (schema.example !== undefined) return schema.example;
    if (schema.const !== undefined) return schema.const;
    if (schema.anyOf || schema.oneOf) return example(spec, (schema.anyOf || schema.oneOf)[0], depth + 1);
    if (schema.default !== undefined) return schema.default;
    if (schema.enum) return schema.enum[0];
    if (schema.type === 'array') return [example(spec, schema.items || {}, depth + 1)];
    if (schema.properties) return Object.fromEntries(Object.entries(schema.properties).map(([key, value]) => [key, example(spec, value, depth + 1)]));
    const type = Array.isArray(schema.type) ? schema.type[0] : schema.type;
    return type === 'boolean' ? true : ['integer', 'number'].includes(type) ? 0 : type === 'object' ? {} : 'string';
  };
  const schemaRows = (spec, source, prefix = '', depth = 0) => {
    if (depth > 5) return [];
    const schema = resolve(spec, source);
    if (schema.type === 'array') return schemaRows(spec, schema.items || {}, prefix + '[]', depth + 1);
    if (!schema.properties || !Object.keys(schema.properties).length) return [{ name: prefix || 'body', type: typeOf(spec, schema), description: [schema.description, ...constraints(spec, schema)].filter(Boolean).join(' ') }];
    return Object.entries(schema.properties).flatMap(([key, value]) => {
      const property = resolve(spec, value);
      const name = prefix ? prefix + '.' + key : key;
      const nested = property.properties || property.type === 'array';
      return [{ name, type: typeOf(spec, property), description: [property.description, (schema.required || []).includes(key) ? 'Required.' : '', ...constraints(spec, property)].filter(Boolean).join(' ') }, ...(nested ? schemaRows(spec, property, name, depth + 1) : [])];
    });
  };
  globalThis.ApiExplorer = { resolve, typeOf, constraints, operations, authLabel, secret, buildRequest, curl, send, example, schemaRows };
})();
