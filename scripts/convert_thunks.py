#!/usr/bin/env python3
"""
Convert src/opengl32/thunks.c into src/opengl32/xthunks.c.

The original thunks.c packs every exported function's arguments into a
"struct <name>_params" and dispatches through the UNIX_CALL indirection.
This script rewrites the file so that each exported function directly calls
the corresponding function of the opengl function table obtained from
NtCurrentTeb()->glTable, e.g:

    void WINAPI glAccum( GLenum op, GLfloat value )
    {
        const struct opengl_funcs *funcs = NtCurrentTeb()->glTable;
        TRACE( "op %d, value %f\\n", op, value );
        if (!funcs->p_glAccum) return;
        funcs->p_glAccum( op, value );
    }

The trailing extension registry (needed by get_function_entry) is copied
verbatim. wow64 handling and the wine unix library plumbing
(__wine_init_unix_call and friends) are intentionally ignored.

Usage: python3 scripts/convert_thunks.py [thunks.c] [xthunks.c]
"""

import re
import sys

# top-level exported function definitions
FUNCRE = re.compile(
    r'^(?P<static>static\s+)?'
    r'(?P<ret>[A-Za-z_][\w \t\*]*?)\s+WINAPI\s+'
    r'(?P<name>\w+)\((?P<args>[^)]*)\)\s*\n'
    r'\{(?P<body>.*?)\n\}\n',
    re.M | re.S)

# struct <name>_params args = { .teb = ..., .field = expr, ... };
PARAMSRE = re.compile(r'^\s*struct \w+_params args\s*=\s*\{(?P<init>[^}]*)\};\s*$')
FIELDRE = re.compile(r'\.(?P<field>\w+)\s*=\s*(?P<expr>[^,]+?)\s*(?:,|$)')

# if ((status = UNIX_CALL( name, &args ))) WARN( "name returned %#lx\n", status );
UNIXCALL_RE = re.compile(
    r'^\s*(?P<else>else\s+)?if\s*\(\(status\s*=\s*UNIX_CALL\(\s*\w+\s*,\s*&args\s*\)\)\)'
    r'\s*WARN\([^;]*\);\s*$')

# if (!get_context_from_handle( hglrcSrc, &args.hglrcSrc )) ...
HANDLE_RE = re.compile(
    r'&args\.(?P<field>\w+)')

HANDLE_FUNCS = ('get_context_from_handle', 'get_sync_from_handle',
                'get_pbuffer_from_handle', 'get_window_from_handle')

STATUS_DECL = re.compile(r'^\s*NTSTATUS status;\s*$')
RET_ARGS = re.compile(r'^\s*return args\.ret;\s*$')


ARGRE = re.compile(r'^(?P<type>.*?)\s*(?P<name>\w+)\s*(?:\[[^]]*\])?$')


def split_args(arglist):
    """Split a C parameter list into [(type, name), ...]."""
    result = []
    for part in arglist.split(','):
        part = part.strip()
        if not part:
            continue
        m = ARGRE.match(part)
        if not m:
            raise ValueError(f'cannot parse parameter: {part!r}')
        if m.group('name') == 'void' and not m.group('type'):
            continue  # "( void )" means no parameters
        result.append((m.group('type').strip(), m.group('name')))
    return result


def join_decl(t, n):
    """Rebuild a C parameter declaration, attaching leading '*' to the name."""
    if t.endswith('*'):
        return f'{t[:-1].rstrip()}*{n}'
    return f'{t} {n}'


def zero_value(ret):
    return 'NULL' if '*' in ret else '0'


def emit(out, line):
    line = line.strip()
    out.append('    ' + line if line else '')


def convert_function(static, ret, name, arglist, body):
    params = split_args(arglist)
    param_types = {n: t for t, n in params}

    lines = body.split('\n')
    out = []
    calls_args = []
    converted_fields = set()
    warned = []

    for line in lines:
        m = PARAMSRE.match(line)
        if m:
            # skip the args struct; record non-trivial field initializers
            for fm in FIELDRE.finditer(m.group('init')):
                field, expr = fm.group('field'), fm.group('expr').strip()
                if field in ('teb', 'ret'):
                    continue
                if expr != field:
                    warned.append(f'{name}: field .{field} initialized with "{expr}"')
            continue

        if STATUS_DECL.match(line):
            continue

        m = HANDLE_RE.search(line)
        if m and any(f in line for f in HANDLE_FUNCS):
            field = m.group('field')
            converted_fields.add(field)
            line = HANDLE_RE.sub(f'&_local_{field}', line)
            emit(out, line)
            continue

        m = UNIXCALL_RE.match(line)
        if m:
            if not calls_args:
                for _, pname in params:
                    calls_args.append(f'_local_{pname}' if pname in converted_fields else pname)
            call = ', '.join(calls_args) if calls_args else ''
            indent = '    ' + (m.group('else') or '')
            if m.group('else'):
                # "else if (...)" tail of an early-exit path (e.g. glGet*v):
                # keep the fallthrough, just dispatch directly
                out.append(f'{indent}if (funcs->p_{name}) funcs->p_{name}( {call} );'.replace('(  )', '()'))
            elif ret.strip() == 'void':
                out.append(f'    if (!funcs->p_{name}) return;')
                out.append(f'    funcs->p_{name}( {call} );'.replace('(  )', '()'))
            else:
                out.append(f'    if (!funcs->p_{name}) return {zero_value(ret)};')
                out.append(f'    return funcs->p_{name}( {call} );'.replace('(  )', '()'))
            continue

        if RET_ARGS.match(line):
            # the return is folded into the direct call above
            continue

        emit(out, line)

    argstr = ', '.join(join_decl(t, n) for t, n in params)
    args_str = f'({argstr})' if argstr else '()'
    header = [f'{static}{ret} WINAPI {name}{args_str}', '{']
    footer = ['}', '']

    body_out = ['    const struct opengl_funcs *funcs = NtCurrentTeb()->glTable;']
    if converted_fields:
        # group local declarations by type
        by_type = {}
        for f in converted_fields:
            by_type.setdefault(param_types[f].rstrip('*').strip(), []).append(f)
        decls = ', '.join(f'{t} ' + ', '.join(f'_local_{f}' for f in sorted(fs))
                          for t, fs in by_type.items())
        body_out.append(f'    {decls};')
    body_out.extend(out)

    return '\n'.join(header + body_out + footer), warned


def main():
    src_path = sys.argv[1] if len(sys.argv) > 1 else 'src/opengl32/thunks.c'
    dst_path = sys.argv[2] if len(sys.argv) > 2 else 'src/opengl32/xthunks.c'

    with open(src_path) as f:
        src = f.read()

    pos = src.index('\nconst struct registry_entry extension_registry[]')
    preamble = src[:pos]
    tail = src[pos:]

    # keep the preamble (includes + debug channel) verbatim, up to the first function
    first = FUNCRE.search(preamble)
    header = preamble[:first.start()].rstrip('\n')
    out = ['/* Automatically generated from thunks.c by scripts/convert_thunks.py; DO NOT EDIT! */',
           '', header, '']

    warned = []
    count = 0
    rest = preamble[first.start():]
    consumed = 0
    while consumed < len(rest):
        m = FUNCRE.match(rest, consumed)
        if not m:
            nl = rest.find('\n', consumed)
            consumed = len(rest) if nl < 0 else nl + 1
            continue
        text, w = convert_function(m.group('static') or '', m.group('ret').strip(),
                                   m.group('name'), m.group('args'), m.group('body'))
        warned.extend(w)
        out.append(text)
        consumed = m.end()
        count += 1

    out.append(tail)

    with open(dst_path, 'w') as f:
        f.write('\n'.join(out))

    print(f'{dst_path}: converted {count} functions')
    for w in warned:
        print(f'WARNING {w}', file=sys.stderr)


if __name__ == '__main__':
    main()