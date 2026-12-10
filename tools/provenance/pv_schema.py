"""JSON Schema subset validator and canonical JSON layout (SPEC-906-R-15, R-18).

Python standard library only. Supports the keywords the schemas in
provenance/schema/ use (draft 2020-12 subset): $ref (local), $defs, type,
properties, required, additionalProperties, items, enum, const, pattern,
minItems, minLength, allOf, anyOf, oneOf, if/then/else.
"""
import json
import re

_TYPES = {
    "object": lambda v: isinstance(v, dict),
    "array": lambda v: isinstance(v, list),
    "string": lambda v: isinstance(v, str),
    "boolean": lambda v: isinstance(v, bool),
    "integer": lambda v: isinstance(v, int) and not isinstance(v, bool),
    "number": lambda v: isinstance(v, (int, float)) and not isinstance(v, bool),
    "null": lambda v: v is None,
}


class SchemaError(Exception):
    """The schema itself is unusable (unknown keyword target, bad $ref)."""


def _resolve(root, ref):
    if not ref.startswith("#/"):
        raise SchemaError(f"only local $ref is supported: {ref}")
    node = root
    for part in ref[2:].split("/"):
        if not isinstance(node, dict) or part not in node:
            raise SchemaError(f"unresolvable $ref {ref}")
        node = node[part]
    return node


def validate(instance, schema, root=None, path="$"):
    """Returns a list of 'path: message' strings; empty when valid."""
    root = schema if root is None else root
    errors = []
    if schema is True or schema == {}:
        return errors
    if schema is False:
        return [f"{path}: no value is allowed here"]
    if "$ref" in schema:
        errors += validate(instance, _resolve(root, schema["$ref"]), root, path)
    if "type" in schema:
        types = schema["type"] if isinstance(schema["type"], list) else [schema["type"]]
        if not any(_TYPES[t](instance) for t in types):
            return errors + [f"{path}: expected {' or '.join(types)}"]
    if "const" in schema and instance != schema["const"]:
        errors.append(f"{path}: must be {json.dumps(schema['const'])}")
    if "enum" in schema and instance not in schema["enum"]:
        errors.append(f"{path}: {json.dumps(instance)} is not one of {json.dumps(schema['enum'])}")
    if isinstance(instance, str):
        if "pattern" in schema and not re.search(schema["pattern"], instance):
            errors.append(f"{path}: {json.dumps(instance)} does not match {schema['pattern']}")
        if "minLength" in schema and len(instance) < schema["minLength"]:
            errors.append(f"{path}: shorter than {schema['minLength']}")
    if isinstance(instance, list):
        if "minItems" in schema and len(instance) < schema["minItems"]:
            errors.append(f"{path}: needs at least {schema['minItems']} item(s)")
        if "items" in schema:
            for i, item in enumerate(instance):
                errors += validate(item, schema["items"], root, f"{path}[{i}]")
    if isinstance(instance, dict):
        props = schema.get("properties", {})
        for key in schema.get("required", []):
            if key not in instance:
                errors.append(f"{path}: required field '{key}' is missing")
        for key, value in instance.items():
            if key in props:
                errors += validate(value, props[key], root, f"{path}.{key}")
            elif "additionalProperties" in schema:
                extra = schema["additionalProperties"]
                if extra is False:
                    errors.append(f"{path}: field '{key}' is not in the schema")
                elif isinstance(extra, dict):
                    errors += validate(value, extra, root, f"{path}.{key}")
    for sub in schema.get("allOf", []):
        errors += validate(instance, sub, root, path)
    if "anyOf" in schema:
        if not any(not validate(instance, s, root, path) for s in schema["anyOf"]):
            errors.append(f"{path}: matches none of the allowed forms")
    if "oneOf" in schema:
        n = sum(1 for s in schema["oneOf"] if not validate(instance, s, root, path))
        if n != 1:
            errors.append(f"{path}: must match exactly one allowed form (matches {n})")
    if "if" in schema:
        if not validate(instance, schema["if"], root, path):
            if "then" in schema:
                errors += validate(instance, schema["then"], root, path)
        elif "else" in schema:
            errors += validate(instance, schema["else"], root, path)
    return errors


def _object_schema(instance, schema, root):
    """The schema that orders the keys of 'instance' (follows $ref and the
    first matching anyOf/oneOf branch)."""
    seen = 0
    while isinstance(schema, dict) and "$ref" in schema and seen < 32:
        schema = _resolve(root, schema["$ref"])
        seen += 1
    if not isinstance(schema, dict):
        return {}
    for key in ("oneOf", "anyOf"):
        for sub in schema.get(key, []):
            if not validate(instance, sub, root):
                return _object_schema(instance, sub, root)
    return schema


def canonical_value(instance, schema, root):
    """Reorders object keys: schema 'properties' order first, then the
    remaining keys alphabetically (SPEC-906-R-15)."""
    if isinstance(instance, dict):
        sch = _object_schema(instance, schema, root)
        props = sch.get("properties", {})
        ordered = [k for k in props if k in instance]
        ordered += sorted(k for k in instance if k not in props)
        out = {}
        for key in ordered:
            sub = props.get(key)
            if sub is None:
                extra = sch.get("additionalProperties")
                sub = extra if isinstance(extra, dict) else {}
            out[key] = canonical_value(instance[key], sub, root)
        return out
    if isinstance(instance, list):
        sch = _object_schema(instance, schema, root)
        return [canonical_value(v, sch.get("items", {}), root) for v in instance]
    return instance


def canonical_text(instance, schema):
    """Canonical layout: schema key order, two-space indentation, one array
    element per line, UTF-8 (no ASCII escaping), LF, final newline."""
    value = canonical_value(instance, schema, schema)
    return json.dumps(value, indent=2, ensure_ascii=False) + "\n"
