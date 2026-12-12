#!/usr/bin/env python3
"""
Writes src/posix/PosixExports.cpp, the table of POSIX layer calls a loaded
program can call by name, and programs/include/pdi_program.h, the one header a
program includes, from the pdi_*.h headers. Each table entry keeps the
conditions its declaration sits under, so a build leaves out what it leaves out
of the layer. The program header declares every call, since a program cannot
know the device's build; a call the device leaves out refuses the load. With
--check it only says whether both files match the headers, failing when a call
was added, renamed or dropped without running it again.

  python3 scripts/gen_program_exports.py [--check]
"""
import glob
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
POSIX = os.path.join(ROOT, "src", "posix")
OUT = os.path.join(POSIX, "PosixExports.cpp")
PROGRAM_OUT = os.path.join(ROOT, "programs", "include", "pdi_program.h")
DECL = re.compile(r"^[A-Za-z_][\w \*]*?\b(pdi_[a-z0-9_]+)\s*\(")

HEAD = """/******************************* POSIX exports ********************************
GENERATED FILE, DO NOT EDIT: run python3 scripts/gen_program_exports.py instead.

This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The POSIX layer's calls by name, for a loaded program to call: the table the
port's loader looks a program's names up in, sorted by name, with the version
of the calls it offers. Written by scripts/gen_program_exports.py from the
pdi_*.h headers; run it again after changing them, which CI checks.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#include "pdi_posix.h"

#if defined(ENABLE_POSIX_API) && defined(ENABLE_PROGRAM_EXEC)

#include "PosixDataTypes.h"
#include <interface/pdi/impl/modules/exec/ProgramProcess.h>

#define PDI_ABI_TEXT(v) #v   /* a number as text */
#define PDI_ABI_NAME(v) "pdi_abi_major_" PDI_ABI_TEXT(v)   /* the name a program built for major v asks for */

const uint32_t pdi_abi_version = ((uint32_t)PDI_ABI_MAJOR << 16) | PDI_ABI_MINOR;

static const posix_export_t s_exports[] = {
"""

TAIL = """};

/**
 * The address of a call a loaded program asks for by name, nullptr when the
 * device has none by that name. A program built for another major version of
 * the calls asks for a version name the device does not have and is refused.
 */
void *programExportedSymbol(const char *_name) {
    if (nullptr == _name) {
        return nullptr;
    }
    if (0 == strcmp(_name, "pdi_abi_version") || 0 == strcmp(_name, PDI_ABI_NAME(PDI_ABI_MAJOR))) {
        return (void *)&pdi_abi_version;
    }
    size_t lo = 0;
    size_t hi = sizeof(s_exports) / sizeof(s_exports[0]);
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int cmp = strcmp(_name, s_exports[mid].m_name);
        if (0 == cmp) {
            return s_exports[mid].m_addr;
        }
        if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return nullptr;
}

#endif
"""


def condition(line):
    """The condition a preprocessor line opens, as an expression, or None."""
    m = re.match(r"#\s*ifdef\s+(\w+)", line)
    if m:
        return "defined(%s)" % m.group(1)
    m = re.match(r"#\s*ifndef\s+(\w+)", line)
    if m:
        return "!defined(%s)" % m.group(1)
    m = re.match(r"#\s*if\s+(.*)", line)
    if m:
        return "(%s)" % m.group(1).split("//")[0].split("/*")[0].strip()
    return None


def declarations():
    """Every pdi_ call declared in the headers, with the conditions it sits under."""
    found = {}
    for path in sorted(glob.glob(os.path.join(POSIX, "pdi_*.h"))):
        stack = []
        comment = False
        for raw in open(path):
            line = raw.strip()
            if comment:
                comment = "*/" not in line
                continue
            if line.startswith("/*") and "*/" not in line:
                comment = True
                continue
            if line.startswith("#"):
                cond = condition(line)
                if cond is not None:
                    stack.append(cond)
                elif re.match(r"#\s*else", line):
                    stack[-1] = "!" + stack[-1] if not stack[-1].startswith("!") else stack[-1][1:]
                elif re.match(r"#\s*endif", line):
                    stack.pop()
                continue
            m = DECL.match(line)
            if m:
                name = m.group(1)
                conds = [c for c in stack[1:] if c not in ("defined(ENABLE_POSIX_API)",)]
                found.setdefault(name, conds)
    return found


def render():
    lines = []
    for name, conds in sorted(declarations().items()):
        entry = '    {"%s", (void *)&%s},' % (name, name)
        if conds:
            lines.append("#if " + " && ".join(conds))
            lines.append(entry)
            lines.append("#endif")
        else:
            lines.append(entry)
    return HEAD + "\n".join(lines) + "\n" + TAIL


PROGRAM_HEAD = """/******************************** pdi program *********************************
GENERATED FILE, DO NOT EDIT: run python3 scripts/gen_program_exports.py instead.

This file is part of the pdi stack.

This is free software. you can redistribute it and/or modify it but without any
warranty.

The one header a program loaded with exec includes: the POSIX layer's calls,
types and values in plain C, taken from the pdi_*.h headers. Every call is
declared; a call the device's build leaves out refuses the load. Referring to
pdi_abi_major_%(major)s makes a device with other calls refuse the program.

Author          : Suraj I.
created Date    : 12th Dec 2026
******************************************************************************/

#ifndef _PDI_PROGRAM_H_
#define _PDI_PROGRAM_H_

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

"""

PROGRAM_TAIL = """
#define PDI_ABI_MAJOR %(major)s   /* the calls' major version this header was written for */
#define PDI_ABI_MINOR %(minor)s   /* the calls' minor version this header was written for */

extern const uint32_t pdi_abi_version;
extern const uint32_t pdi_abi_major_%(major)s;

#ifdef __cplusplus
}
#endif

#endif
"""


def header_order():
    """The pdi_*.h headers, each after the ones it includes."""
    order = []

    def visit(name):
        if name in order:
            return
        for inner in re.findall(r'#include "(pdi_\w+\.h)"', open(os.path.join(POSIX, name)).read()):
            visit(inner)
        order.append(name)

    visit("pdi_posix.h")
    return order


def abi_version():
    text = open(os.path.join(POSIX, "pdi_posix.h")).read()
    return (re.search(r"#define PDI_ABI_MAJOR (\d+)", text).group(1),
            re.search(r"#define PDI_ABI_MINOR (\d+)", text).group(1))


def public_limits(body):
    """The values of PosixConfig.h the program header's types and calls name."""
    defines = {}
    for line in open(os.path.join(POSIX, "PosixConfig.h")):
        m = re.match(r"#define (\w+) (.*)", line.rstrip())
        if m:
            defines[m.group(1)] = line.rstrip()
    wanted = set()
    pending = [body]
    while pending:
        text = pending.pop()
        for name, line in defines.items():
            if name not in wanted and re.search(r"\b%s\b" % name, text):
                wanted.add(name)
                pending.append(line.split(None, 2)[2])
    out = []
    for name in sorted(wanted):
        out += ["#ifndef %s" % name, defines[name], "#endif"]
    return out


def program_body(path):
    """A header's text with the framework's build conditions, its guard,
    its banner and its includes of the layer taken out."""
    out = []
    dropped = []
    banner = True
    for raw in open(path):
        line = raw.rstrip()
        if banner:
            banner = not line.endswith("*/")
            continue
        directive = line.strip()
        if directive.startswith("#"):
            if re.match(r"#\s*if", directive):
                drop = "ENABLE_" in directive or re.match(r"#\s*ifndef\s+_PDI_\w+_H_", directive)
                dropped.append(bool(drop))
                if drop:
                    continue
            elif re.match(r"#\s*endif", directive):
                if dropped.pop():
                    continue
            elif re.match(r"#\s*define\s+_PDI_\w+_H_\s*$", directive) or re.match(r'#\s*include\s+"', directive):
                continue
        out.append(line)
    text = "\n".join(out)
    return re.sub(r"\n{3,}", "\n\n", text).strip("\n")


def render_program():
    major, minor = abi_version()
    parts = []
    for name in header_order():
        body = program_body(os.path.join(POSIX, name))
        body = re.sub(r"#define PDI_ABI_M\w+ .*\n?|extern const uint32_t pdi_abi_version;\n?", "", body).strip("\n")
        if body:
            parts.append(body)
    text = "\n\n".join(parts)
    text = re.sub(r"\bnullptr\b", "NULL", text)
    text = "\n".join(re.sub(r"\s*=\s*[^,()]+(?=[,)])", "", line) if DECL.match(line) else line
                     for line in text.split("\n"))
    text = "\n".join(public_limits(text)) + "\n\n" + text
    values = {"major": major, "minor": minor}
    return PROGRAM_HEAD % values + text + "\n" + PROGRAM_TAIL % values


def main():
    outputs = [(OUT, render()), (PROGRAM_OUT, render_program())]
    if "--check" in sys.argv:
        stale = [p for p, text in outputs if not (os.path.exists(p) and open(p).read() == text)]
        for p in stale:
            print("%s is out of date: run python3 scripts/gen_program_exports.py" % os.path.relpath(p, ROOT))
        if not stale:
            print("PosixExports.cpp and pdi_program.h match the headers")
        return 1 if stale else 0
    for p, text in outputs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "w").write(text)
        print("wrote %s" % os.path.relpath(p, ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
