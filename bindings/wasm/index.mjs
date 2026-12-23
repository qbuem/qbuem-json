import createCore from './dist/qbuem_json.mjs';

/** Loads the module. See index.d.ts. */
export default async function createQbuemJson() {
  const core = await createCore();
  const orThrow = (f) => (...texts) => {
    const result = f(...texts);
    if (typeof result !== 'string') throw result;
    return result;
  };
  return {
    validate: (json) => core.validate(json),
    check: (json) => void orThrow(core.check)(json),
    minify: orThrow(core.minify),
    prettify: orThrow(core.prettify),
    canonicalize: orThrow(core.canonicalize),
    query: orThrow(core.query),
    diff: orThrow(core.diff),
    applyPatch: orThrow(core.applyPatch),
  };
}
