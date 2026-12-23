// Types of the qbuem-json WebAssembly module. All texts are JSON.

/** What is thrown for a text that is not JSON. */
export interface JsonSyntaxError extends SyntaxError {
  /** Position of the wrong byte in the UTF-8 form of the text. */
  offset: number;
  /** From 1. */
  line: number;
  /** From 1, in bytes. */
  column: number;
}

/** All functions but `validate` throw a JsonSyntaxError if a text is not valid JSON. */
export interface QbuemJson {
  /** Whether it is valid JSON (RFC 8259). Never throws. */
  validate(json: string): boolean;
  /** Does nothing if it is valid JSON, and throws an error with the position if not. */
  check(json: string): void;
  /** Without white space. */
  minify(json: string): string;
  /** Indented by 0 to 16 spaces per level. */
  prettify(json: string, indent: number): string;
  /** The one form for signatures and hashes (RFC 8785). */
  canonicalize(json: string): string;
  /** An array of all values that a JSONPath (RFC 9535) selects. Throws if the path is wrong. */
  query(json: string, path: string): string;
  /** The JSON Patch (RFC 6902) that turns one text into the other. */
  diff(from: string, to: string): string;
  /** Applies a JSON Patch (RFC 6902): all of it, or it throws. */
  applyPatch(json: string, patch: string): string;
}

/** Loads the module. */
export default function createQbuemJson(): Promise<QbuemJson>;
