#!/usr/bin/env python3
"""
Wine .spec file parser for extracting exports and aliases.

In Wine's .spec format:
- Lines starting with '@' are export aliases (functions exported from the DLL)
  Format: @ stdcall|stub [options] ExportName(args) InternalName
- Lines starting with a number are internal/private stub definitions
  Format: NNNN stdcall|stub [options] FunctionName(args) # InternalName
- Lines with '@' as the function name (e.g., "1502 stub @") are unnamed placeholders

Examples:
    2503 stdcall DelegateInput(ptr ptr)  # NtUserDelegateInput
    @ stdcall GetMouseMovePointsEx(long ptr ptr long long) NtUserGetMouseMovePointsEx

The '@' line declares "GetMouseMovePointsEx" as an exported alias that maps to
the internal "NtUserGetMouseMovePointsEx" implementation.

Usage:
    python3 spec_parser.py <path_to_spec_file>
    python3 spec_parser.py <path_to_spec_file> --json
    python3 spec_parser.py <path_to_spec_file> --aliases-only
    python3 spec_parser.py <path_to_spec_file> --version-script
"""

import argparse
import json
import re
import sys
from dataclasses import dataclass, field, asdict
from pathlib import Path
from typing import Optional

# Regex patterns
ORDINAL_RE = re.compile(r'^(\d+)\s+(\w+)\s+(-\S+)?\s*([\w@]+)\s*(\([^)]*\))?\s*(.*?)$')
ALIAS_RE = re.compile(r'^@\s+(\w+)\s+(-\S+)?\s*([\w@]+)\s*(\([^)]*\))?\s*(.*?)$')
COMMENT_RE = re.compile(r'^#\s*(.*)')


@dataclass
class FunctionEntry:
    ordinal: Optional[int]
    calling_convention: str
    options: list
    name: str
    arguments: list
    internal_name: str
    line_number: int
    raw_line: str
    is_alias: bool


@dataclass
class SpecFile:
    path: str
    exports: list = field(default_factory=list)
    internal_functions: list = field(default_factory=list)
    comments: list = field(default_factory=list)

    def to_dict(self):
        return {
            "path": self.path,
            "export_count": len(self.exports),
            "internal_function_count": len(self.internal_functions),
            "exports": [asdict(f) for f in self.exports],
            "internal_functions": [asdict(f) for f in self.internal_functions],
            "comments": self.comments[:20]
        }


def parse_args(arg_str):
    """Parse argument string like '(ptr long str)' into ['ptr', 'long', 'str']."""
    if not arg_str:
        return []
    content = arg_str.strip("()")
    if not content:
        return []
    args = []
    depth = 0
    current = ""
    for ch in content:
        if ch == '(':
            depth += 1
            current += ch
        elif ch == ')':
            depth -= 1
            current += ch
        elif ch == ' ' and depth == 0:
            if current.strip():
                args.append(current.strip())
            current = ""
        else:
            current += ch
    if current.strip():
        args.append(current.strip())
    return args


INTERNAL_TYPES = {
    'ptr', 'long', 'int', 'short', 'char', 'wstr', 'str',
    'handle', 'void', 'bool', 'dword', 'qword', 'float', 'double',
    'int8', 'int16', 'int32', 'int64', 'uint8', 'uint16', 'uint32',
    'uint64', 'byte', 'word', 'lcwstr', 'lstr'
}

# Mapping from spec type names to C type names for alias generation
SPEC_TYPE_MAP = {
    'ptr': 'void*',
    'long': 'LONG',
    'int': 'INT',
    'short': 'SHORT',
    'char': 'CHAR',
    'wstr': 'LPCWSTR',
    'str': 'LPCSTR',
    'handle': 'HANDLE',
    'void': 'void',
    'bool': 'BOOL',
    'dword': 'DWORD',
    'qword': 'DWORD64',
    'float': 'FLOAT',
    'double': 'DOUBLE',
    'int8': 'INT8',
    'int16': 'INT16',
    'int32': 'INT32',
    'int64': 'INT64',
    'uint8': 'UINT8',
    'uint16': 'UINT16',
    'uint32': 'UINT32',
    'uint64': 'UINT64',
    'byte': 'BYTE',
    'word': 'WORD',
    'lcwstr': 'LPCWSTR',
    'lstr': 'LPCSTR',
}

def spec_type_to_c_type(t):
    """Convert a spec type name to a C type name."""
    return SPEC_TYPE_MAP.get(t, t)


def get_internal_name(rest):
    """Extract internal function name from rest of line."""
    # Try comment format: # Name
    m = re.search(r'#\s*(\w+)$', rest)
    if m:
        return m.group(1)
    # Try direct name at end
    m = re.search(r'(\w+)$', rest.strip())
    if m:
        name = m.group(1)
        if name not in INTERNAL_TYPES:
            return name
    return ""


def parse_spec(filepath):
    """Parse a .spec file and return a SpecFile object."""
    spec = SpecFile(path=filepath)

    with open(filepath, 'r') as f:
        lines = f.readlines()

    for lineno, line in enumerate(lines, 1):
        stripped = line.strip()
        if not stripped:
            continue

        # Comments
        if stripped.startswith('#'):
            spec.comments.append({"line_number": lineno, "content": stripped[1:].strip()})
            continue

        # Alias lines: @ stdcall Name(args) Internal
        m = ALIAS_RE.match(stripped)
        if m:
            func = FunctionEntry(
                ordinal=None,
                calling_convention=m.group(1),
                options=[m.group(2)] if m.group(2) else [],
                name=m.group(3),
                arguments=parse_args(m.group(4)),
                internal_name=get_internal_name(m.group(5) or ""),
                line_number=lineno,
                raw_line=stripped,
                is_alias=True
            )
            spec.exports.append(func)
            continue

        # Ordinal lines: NNNN stdcall Name(args) # Internal
        m = ORDINAL_RE.match(stripped)
        if m:
            # Skip unnamed placeholders (@)
            if m.group(4) == '@':
                continue
            func = FunctionEntry(
                ordinal=int(m.group(1)),
                calling_convention=m.group(2),
                options=[m.group(3)] if m.group(3) else [],
                name=m.group(4),
                arguments=parse_args(m.group(5)),
                internal_name=get_internal_name(m.group(6) or ""),
                line_number=lineno,
                raw_line=stripped,
                is_alias=False
            )
            spec.internal_functions.append(func)
            continue

    return spec


def format_table(spec):
    """Print exports and internal functions as tables."""
    print(f"\n{'='*90}")
    print(f"{'Exports (Aliases)':^90}")
    print(f"{'='*90}")
    print(f"{'Line':<6} {'Conv':<10} {'Opts':<10} {'Export':<30} {'Internal':<25}")
    print(f"{'-'*6} {'-'*10} {'-'*10} {'-'*30} {'-'*25}")

    for exp in spec.exports:
        internal = exp.internal_name or "-"
        opts = " ".join(exp.options) if exp.options else "-"
        print(f"{exp.line_number:<6} {exp.calling_convention:<10} {opts:<10} {exp.name:<30} {internal:<25}")

    if spec.internal_functions:
        print(f"\n{'='*90}")
        print(f"{'Internal Functions (non-exported)':^90}")
        print(f"{'='*90}")
        print(f"{'Ordinal':<10} {'Conv':<10} {'Opts':<10} {'Name':<30} {'Internal':<25}")
        print(f"{'-'*10} {'-'*10} {'-'*10} {'-'*30} {'-'*25}")

        for func in spec.internal_functions:
            internal = func.internal_name or "-"
            opts = " ".join(func.options) if func.options else "-"
            ordinal = str(func.ordinal) if func.ordinal else "  -"
            print(f"{ordinal:<10} {func.calling_convention:<10} {opts:<10} {func.name:<30} {internal:<25}")

    print(f"\n{'='*90}")
    print(f"Summary: {len(spec.exports)} exports, {len(spec.internal_functions)} internal functions")
    print(f"{'='*90}\n")


def get_exported_names(spec):
    """Get list of function names that are publicly exported.
    
    Includes:
    - @ stdcall entries that don't have -private option
    - Ordinal-based entries (lines starting with numbers) that don't have -private
    Excludes @ stub entries, @ stdcall -private, @ stdcall -arch=*, and
    ordinal entries with -private
    """
    exports = []
    # Collect from @ stdcall aliases
    for exp in spec.exports:
        if exp.calling_convention == 'stdcall' and '-private' not in exp.options:
            exports.append(exp.name)
    # Collect from ordinal-based exports (lines starting with numbers)
    for func in spec.internal_functions:
        if func.calling_convention == 'stdcall' and '-private' not in func.options:
            exports.append(func.name)
    return sorted(exports)


def generate_version_script(spec):
    """Generate a GNU ld version script for symbol versioning.
    
    Exports only public API functions (@ stdcall without -private),
    hiding all internal symbols including stubs and private exports.
    """
    exports = get_exported_names(spec)
    version_name = "WINE_1.0"

    lines = []
    lines.append(f"{version_name} {{")
    lines.append("  global:")
    for name in exports:
        lines.append(f"    {name};")
    lines.append("  local:")
    lines.append("    *;")
    lines.append("};")
    return "\n".join(lines)


def generate_c_aliases(spec):
    """Generate a C source file with function implementations that call the internal functions.
    
    Generates prototype declarations for internal functions and actual wrapper functions
    for each alias. Each wrapper forwards all arguments to the internal function.
    """
    # Collect unique internal functions and their aliases
    # internal_funcs: internal_name -> list of argument types
    internal_funcs = {}
    # alias_map: export_name -> (internal_name, list of argument types)
    alias_map = {}
    
    for exp in spec.exports:
        if exp.internal_name and exp.name != exp.internal_name:
            internal_funcs[exp.internal_name] = exp.arguments
            alias_map[exp.name] = (exp.internal_name, exp.arguments)

    # Also collect from internal functions
    for func in spec.internal_functions:
        if func.internal_name and func.name and func.name != '@' and func.name != func.internal_name:
            internal_funcs[func.internal_name] = func.arguments
            alias_map[func.name] = (func.internal_name, func.arguments)

    # Sort by internal name for deterministic output
    internal_names_sorted = sorted(internal_funcs.keys())
    
    def generate_arg_list(args, prefix='arg'):
        """Generate argument list like 'type arg0, type arg1'."""
        if not args:
            return 'void'
        return ', '.join('{} {}'.format(spec_type_to_c_type(t), '{}_{}'.format(prefix, i)) 
                         for i, t in enumerate(args))
    
    def generate_arg_passing(args):
        """Generate argument passing like 'arg_0, arg_1'."""
        if not args:
            return ''
        return ', '.join('arg_{}'.format(i) for i in range(len(args)))

    lines = []
    lines.append("/*")
    lines.append(" * Auto-generated by spec_parser.py - do not edit")
    lines.append(" * Generated from .spec file: {}".format(spec.path))
    lines.append(" * Creates export aliases as wrapper functions that call the internal functions.")
    lines.append(" */")
    lines.append("")
    lines.append('#include "windef.h"')
    lines.append("")
    lines.append("/*")
    lines.append(" * Internal function prototypes (declared elsewhere)")
    lines.append(" */")
    lines.append("")

    for func_name in internal_names_sorted:
        args = internal_funcs[func_name]
        ret_type = 'void'
        lines.append('extern {} {}({});'.format(
            ret_type, func_name, generate_arg_list(args, prefix='arg')))

    lines.append("")
    lines.append("/*")
    lines.append(" * Export aliases - wrapper functions that forward to internal functions")
    lines.append(" */")
    lines.append("")

    for export_name in sorted(alias_map.keys()):
        internal_name, args = alias_map[export_name]
        ret_type = 'void'
        lines.append('{} {}({})'.format(ret_type, export_name, generate_arg_list(args, prefix='arg')))
        lines.append('{')
        lines.append('    {}({});'.format(internal_name, generate_arg_passing(args)))
        lines.append('}')
        lines.append("")

    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Parse Wine .spec files for exports and aliases")
    parser.add_argument("spec_file", help="Path to the .spec file")
    parser.add_argument("--json", action="store_true", help="Output as JSON")
    parser.add_argument("--aliases-only", action="store_true", help="Show only exports with internal name (aliases)")
    parser.add_argument("--internal-only", action="store_true", help="Show only internal functions")
    parser.add_argument("--csv", action="store_true", help="Output exports as CSV")
    parser.add_argument("--c-aliases", action="store_true", help="Generate C source with __attribute__((alias(...)))")
    parser.add_argument("--version-script", action="store_true", help="Generate GNU ld version script (.sym)")
    parser.add_argument("--output", type=str, default=None, help="Output file path (default: stdout)")

    args = parser.parse_args()
    spec_path = Path(args.spec_file)

    if not spec_path.exists():
        print(f"Error: File '{args.spec_file}' not found.")
        sys.exit(1)

    spec = parse_spec(str(spec_path))

    if args.json:
        print(json.dumps(spec.to_dict(), indent=2))
    elif args.version_script:
        exports = get_exported_names(spec)
        print(f"Found {len(exports)} exported symbol(s).")
        output = generate_version_script(spec)
        if args.output:
            Path(args.output).write_text(output)
            print(f"Written version script to {args.output}")
        else:
            print(output)
    elif args.csv:
        print("export_name,arguments,internal_name,calling_convention,line_number")
        for exp in spec.exports:
            args_str = ";".join(exp.arguments) if exp.arguments else ""
            internal = exp.internal_name or ""
            print(f"{exp.name},{args_str},{internal},{exp.calling_convention},{exp.line_number}")
    elif args.c_aliases:
        output = generate_c_aliases(spec)
        if args.output:
            Path(args.output).write_text(output)
            print(f"Written {len(output)} bytes to {args.output}")
        else:
            print(output)
    elif args.aliases_only:
        # Only show exports that have an internal name (true aliases)
        aliased_exports = [e for e in spec.exports if e.internal_name]
        print(f"Found {len(aliased_exports)} alias(es) (exports with internal name):")
        for exp in aliased_exports:
            args_str = f"({', '.join(exp.arguments)})" if exp.arguments else "()"
            print(f"  @{exp.calling_convention} {exp.name}{args_str} -> {exp.internal_name}")
    elif args.internal_only:
        print(f"Found {len(spec.internal_functions)} internal function(s):")
        for func in spec.internal_functions:
            ordinal = f"{func.ordinal}" if func.ordinal else ""
            args_str = f"({', '.join(func.arguments)})" if func.arguments else ""
            internal = f" -> {func.internal_name}" if func.internal_name else ""
            print(f"  {ordinal} {func.calling_convention} {func.name}{args_str}{internal}")
    else:
        format_table(spec)


if __name__ == "__main__":
    main()
