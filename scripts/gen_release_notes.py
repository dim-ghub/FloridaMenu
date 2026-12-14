#!/usr/bin/env python3
"""Generate GitHub Release notes by diffing Florida menu pages/rows between two git refs.

Detects:
  - Added menu pages and rows
  - Adjusted menu rows (changed kind, slider min/max/step, list options, or submenu target)
  - Removed menu pages and rows
  - Commit summary since previous tag
"""
import argparse
import re
import subprocess
import sys

KIND_NAMES = {
    "ROW_SUB": "submenu",
    "ROW_TOGGLE": "toggle",
    "ROW_ACTION": "action",
    "ROW_LIST": "list",
    "ROW_SECTION": "section",
    "ROW_SLIDER": "slider",
    "ROW_INFO": "info",
}


def git(*args, check=True):
    r = subprocess.run(["git", *args], capture_output=True, text=True)
    if check and r.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)} failed: {r.stderr.strip()}")
    return r.stdout


def git_show(ref, path):
    r = subprocess.run(["git", "show", f"{ref}:{path}"], capture_output=True, text=True)
    return r.stdout if r.returncode == 0 else None


def git_ls_files(ref, prefix):
    r = subprocess.run(["git", "ls-tree", "-r", "--name-only", ref, prefix], capture_output=True, text=True)
    return [l for l in r.stdout.splitlines() if l.strip()] if r.returncode == 0 else []


def parse_string_list(body):
    return [m.group(1) for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', body)]


def parse_menu_at(ref):
    """Return {page_title: [(label, meta_dict), ...]} for a git ref."""
    pages_h = git_show(ref, "src/data/menu_pages.h")
    if not pages_h:
        return {}

    # 1. Parse opts_* string arrays
    opts = {}
    for m in re.finditer(r'static\s+const\s+char\s+\*const\s+(\w+)\[\]\s*=\s*\{([^}]+)\};', pages_h):
        opts[m.group(1)] = parse_string_list(m.group(2))

    # 2. Parse rows_XX arrays
    row_tables = {}
    row_re = re.compile(
        r'\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*(ROW_\w+)\s*,\s*(0x[0-9a-fA-F]+|\d+)\s*,\s*'
        r'(\w+)\s*,\s*(?:"(?:[^"\\]|\\.)*"|NULL|\w+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\}'
    )
    for m in re.finditer(r'static\s+row\s+(rows_[0-9a-fA-F]+)\[\]\s*=\s*\{(.*?)\n\};', pages_h, re.S):
        name, body = m.group(1), m.group(2)
        items = []
        for rm in row_re.finditer(body):
            label, kind, target, opt_name, mn, mx, step, _val = rm.groups()
            if kind == "ROW_SECTION":
                continue
            items.append((
                label,
                {
                    "kind": kind,
                    "target": int(target, 0),
                    "options": opts.get(opt_name, []) if opt_name != "NULL" else [],
                    "min": int(mn),
                    "max": int(mx),
                    "step": int(step),
                },
            ))
        row_tables[name] = items

    # 3. Map page id -> title & static rows
    result = {}
    id_to_title = {}
    for m in re.finditer(
        r'\[(0x[0-9a-fA-F]+|\d+)\]\s*=\s*\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*(rows_[0-9a-fA-F]+|NULL)\s*,',
        pages_h,
    ):
        pid = int(m.group(1), 0)
        title = m.group(2)
        tbl = m.group(3)
        id_to_title[pid] = title
        if tbl in row_tables:
            result[title] = list(row_tables[tbl])
        else:
            result.setdefault(title, [])

    # 4. Also parse dynamic menu_rowdef arrays in src/features/
    rd_re = re.compile(
        r'\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*(ROW_\w+)\s*,\s*\d+\s*,\s*([^,]+?)\s*,\s*(\w+)\s*,\s*'
        r'(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)'
    )
    for path in git_ls_files(ref, "src/features"):
        if not path.endswith(".c"):
            continue
        src = git_show(ref, path)
        if not src or "menu_set_page_rows" not in src:
            continue
        local_opts = dict(opts)
        for m in re.finditer(r'static\s+const\s+char\s+\*const\s+(\w+)\[\]\s*=\s*\{([^}]+)\};', src):
            local_opts[m.group(1)] = parse_string_list(m.group(2))
        arrays = {}
        for m in re.finditer(r'static\s+const\s+menu_rowdef\s+(\w+)\[\]\s*=\s*\{(.*?)\n\s*\};', src, re.S):
            arr_name, body = m.group(1), m.group(2)
            items = []
            for rm in rd_re.finditer(body):
                label, kind, target, opt_name, mn, mx, step, _val = rm.groups()
                if kind == "ROW_SECTION":
                    continue
                items.append((
                    label,
                    {
                        "kind": kind,
                        "target": target.strip(),
                        "options": local_opts.get(opt_name, []) if opt_name != "NULL" else [],
                        "min": int(mn),
                        "max": int(mx),
                        "step": int(step),
                    },
                ))
            arrays[arr_name] = items
        for m in re.finditer(r'menu_set_page_rows\s*\(\s*(\w+)\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*(\w+)\s*,', src):
            _pg, title, arr_name = m.groups()
            if arr_name in arrays:
                result[title] = list(arrays[arr_name])

    return result


def describe_adjustment(old, new):
    changes = []
    if old["kind"] != new["kind"]:
        changes.append(f"type {KIND_NAMES.get(old['kind'], old['kind'])} -> {KIND_NAMES.get(new['kind'], new['kind'])}")
    if new["kind"] == "ROW_SLIDER" and (
        old["min"] != new["min"] or old["max"] != new["max"] or old["step"] != new["step"]
    ):
        changes.append(f"range {old['min']}..{old['max']} (step {old['step']}) -> {new['min']}..{new['max']} (step {new['step']})")
    if new["kind"] == "ROW_LIST" and old["options"] != new["options"]:
        added_o = [o for o in new["options"] if o not in old["options"]]
        removed_o = [o for o in old["options"] if o not in new["options"]]
        parts = []
        if added_o:
            parts.append("added " + ", ".join(f"`{o}`" for o in added_o))
        if removed_o:
            parts.append("removed " + ", ".join(f"`{o}`" for o in removed_o))
        if not parts:
            parts.append("reordered options")
        changes.append("options: " + "; ".join(parts))
    if old["kind"] == "ROW_SUB" and new["kind"] == "ROW_SUB" and old["target"] != new["target"]:
        changes.append(f"target {old['target']} -> {new['target']}")
    return "; ".join(changes)


def prev_tag_for(to_ref):
    r = subprocess.run(["git", "describe", "--tags", "--abbrev=0", f"{to_ref}^"], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 and r.stdout.strip() else None


def index_rows(rows):
    """Key rows by (label, occurrence_idx) so duplicate labels on the same page don't collide."""
    seen = {}
    out = {}
    for lbl, meta in rows:
        n = seen.get(lbl, 0)
        seen[lbl] = n + 1
        out[(lbl, n)] = meta
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--from", dest="from_ref", default=None, help="Previous tag/ref (auto-detected if omitted)")
    ap.add_argument("--to", dest="to_ref", default="HEAD", help="Target tag/ref (default HEAD)")
    ap.add_argument("--version", default=None, help="Release version label for heading")
    args = ap.parse_args()

    from_ref = args.from_ref or prev_tag_for(args.to_ref)
    ver = args.version or args.to_ref

    new_menu = parse_menu_at(args.to_ref)
    old_menu = parse_menu_at(from_ref) if from_ref else {}

    added_pages = []
    removed_pages = []
    added_rows = {}
    removed_rows = {}
    adjusted_rows = {}

    if from_ref:
        for title, rows in new_menu.items():
            if title not in old_menu or (not old_menu[title] and rows):
                if rows:
                    added_pages.append((title, rows))
                continue
            old_map = index_rows(old_menu[title])
            new_map = index_rows(rows)
            for key, meta in new_map.items():
                lbl = key[0]
                if key not in old_map:
                    added_rows.setdefault(title, []).append((lbl, meta))
                else:
                    adj = describe_adjustment(old_map[key], meta)
                    if adj:
                        adjusted_rows.setdefault(title, []).append((lbl, adj))
            for key, meta in old_map.items():
                if key not in new_map:
                    removed_rows.setdefault(title, []).append((key[0], meta))

        for title, rows in old_menu.items():
            if title not in new_menu and rows:
                removed_pages.append((title, rows))

    lines = [f"## Florida {ver}", ""]
    if from_ref:
        lines.append(f"Changes since `{from_ref}`:")
        lines.append("")
    else:
        total_pages = sum(1 for r in new_menu.values() if r)
        total_rows = sum(len(r) for r in new_menu.values())
        lines.append(f"Initial release with **{total_pages}** menu pages and **{total_rows}** features.")
        lines.append("")

    if added_pages or added_rows:
        lines.append("### Added Menu Features")
        for title, rows in added_pages:
            sample = ", ".join(f"`{lbl}`" for lbl, _ in rows)
            lines.append(f"- **New page — {title}**: {sample}")
        for title, rows in added_rows.items():
            items = ", ".join(f"`{lbl}` *({KIND_NAMES.get(m['kind'], m['kind'])})*" for lbl, m in rows)
            lines.append(f"- **{title}**: {items}")
        lines.append("")

    if adjusted_rows:
        lines.append("### Adjusted Menu Features")
        for title, items in adjusted_rows.items():
            for lbl, adj in items:
                lines.append(f"- **{title} → {lbl}**: {adj}")
        lines.append("")

    if removed_pages or removed_rows:
        lines.append("### Removed Menu Features")
        for title, _rows in removed_pages:
            lines.append(f"- **Removed page — {title}**")
        for title, rows in removed_rows.items():
            items = ", ".join(f"`{lbl}`" for lbl, _ in rows)
            lines.append(f"- **{title}**: {items}")
        lines.append("")

    # Commits section
    log_range = f"{from_ref}..{args.to_ref}" if from_ref else args.to_ref
    commits = [l for l in git("log", log_range, "--pretty=format:- %s (`%h`)", "--no-merges", check=False).splitlines() if l.strip()]
    if commits:
        lines.append("### Commits")
        lines.extend(commits[:40])
        if len(commits) > 40:
            lines.append(f"- *...and {len(commits) - 40} more commits*")
        lines.append("")

    sys.stdout.write("\n".join(lines))


if __name__ == "__main__":
    main()
