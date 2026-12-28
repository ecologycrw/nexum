"""Keeps the documentation aligned: links, cited files, specs, STATUS, ADRs, TECH_DEBT and PROPOSALS.

The rules come from docs/WORKFLOW.md and docs/adr/0026-documentacao-como-memoria.md. The clean-room sections
("Fontes da central usadas" in the plan, "Sala limpa" in the report) come from docs/adr/0027-*.md. The tags that tie a
criterion to its tests are read from the C++, Python and CMake tests, as docs/CONVENTIONS.md ("Testes") describes, and
each one goes only in the tests of the programs that the plan cites for its criterion (P-0050). During a slice, that is
checked for each criterion as soon as its tasks are all done (P-0082).

The report of a slice says what was run before of each step that the owner tests (P-0083). The "Agora" of the STATUS
stays short, and what tells how things are now cites only the provisional items that are still in the table (P-0085).
"""

from __future__ import annotations

import ast
import re
import warnings
from collections import Counter
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import unquote

from . import markdown
from .cmake_language import commands, line_comments
from .findings import Finding
from .repository import iter_files, read_text, relative

NAME = "docs"
SPEC_STATUSES = ("rascunho", "aprovada", "em-andamento", "concluida")
ADR_STATUSES = ("proposta", "aceita", "substituida", "rejeitada")
PROPOSAL_STATUSES = ("aberta", "aceita", "descartada")

_SPEC_FOLDER = re.compile(r"^\d{4}-[a-z0-9]+(?:-[a-z0-9]+)*$")
_SPEC_NUMBER = re.compile(r"^\d{4}$")
_CRITERION = re.compile(r"^\s*[-*]\s+\**(?P<id>CA-\d{2})\**\s*:")
_TAG = re.compile(r"\[\d{4}-CA-\d{2}\]")
# The tests of the checks themselves, which are Python (P-0024).
_CHECK_TESTS = ("scripts", "checks", "tests")
# It declares tests in any folder, as the one of a program does for the runs of that program (P-0082).
_BUILD_FILE = "CMakeLists.txt"
_ADR_FILE = re.compile(r"^(?P<number>\d{4})-[a-z0-9]+(?:-[a-z0-9]+)*\.md$")
_DEBT_DESTINATION = re.compile(r"^(fatia (\d+|de [\w ]+|da [\w ]+|do [\w ]+)|M\d+)$", re.IGNORECASE)
# A destination that already passed is refused too (P-0042): a slice whose spec is finished, and the milestones already
# closed (docs/ROADMAP.md), which the retrospective of the slice that closes one adds here. The destinations of the
# proposals are free text, often of something done, and stay out.
_DEBT_SLICE = re.compile(r"^fatia (?P<number>\d+)$", re.IGNORECASE)
_DEBT_MILESTONE = re.compile(r"^M(?P<number>\d+)$", re.IGNORECASE)
_CLOSED_MILESTONES = frozenset({0, 1, 2})
_STILL_TO_COME = "move it to a slice or a milestone still to come"
_PROPOSAL_HEADING = re.compile(r"^###\s+(?P<id>P-\d{4})\b")
_PROPOSAL_STATUS = re.compile(r"^\s*[-*]\s+Status:\s*(?P<value>[\w-]+)")
_VISUAL_PROOF = "Prova visual"
_VISUAL_PROOF_MISSING = "needs a '## Prova visual' section: describe the proof or write that it does not apply"
_CENTRAL_SOURCES = "Fontes da central usadas"
_CENTRAL_SOURCES_MISSING = (
    "needs a '## Fontes da central usadas' section: list the specs and findings used, or write that the slice "
    "implements no behavior of the original (INV-16)"
)
_SUFFICIENCY = "Suficiência das descrições"
_SUFFICIENCY_MISSING = (
    "needs a '## Suficiência das descrições' section: check that each description of the knowledge center says "
    "everything the code and the tests need, or write that it does not apply (INV-16)"
)
_OPEN_QUESTIONS = re.compile(r"^\s*Perguntas abertas para a central:\s*(?P<answer>.*?)\s*$")
_NO_OPEN_QUESTIONS = re.compile(r"^nenhuma\.?$", re.IGNORECASE)
# Each fuzz target that the plan of a finished slice cites for its outside data exists in the build (P-0046). Before the
# code the targets do not exist yet, so only the finished slices are checked. A name is code, as the template writes it.
_OUTSIDE_DATA = re.compile(r"^##\s+Dados de fora \(INV-12\)\s*$")
_FUZZ_TARGET_COLUMN = "alvo de fuzzing"
_CODE_SPAN = re.compile(r"`(?P<text>[^`]+)`")
_FUZZ_TARGET_COMMAND = "nexum_add_fuzz_target"
_CMAKE_VARIABLE = re.compile(r"\$\{[^}]*\}")
_LOOP_WORD = re.compile(r"[A-Za-z0-9_]+")
_LOOP_KEYWORDS = frozenset({"IN", "ITEMS", "LISTS", "RANGE", "ZIP_LISTS"})
# The tag of a criterion goes only in the tests of the programs that the row of the criterion in the table "Testes" of
# the plan cites (P-0050). The plans of slices 0 to 6 were written before the rule, so only the finished slices from the
# seventh on are checked. In a slice in progress the tests are not all there yet, so only the criteria whose tasks are
# all done are checked, for the place of the tag and for a tag that is missing (P-0082). A criterion whose proof starts
# with the words below has its proof only in the report.
_FIRST_SLICE_WITH_CITED_PROGRAMS = 7
_TASK = re.compile(r"^- \[(?P<mark>[ x~!])\] T\d+:(?P<text>.*)$")
_DONE = "x"
_MANUAL_PROOF = "verificação manual"
_TESTS = re.compile(r"^##\s+Testes\s*$")
_CRITERION_COLUMN = "critério"
_PROOF_COLUMN = "como é provado"
_CRITERION_ID = re.compile(r"\bCA-\d{2}\b")
_TEST_PROGRAM_COMMANDS = frozenset({"nexum_add_tests", _FUZZ_TARGET_COMMAND, "target_sources"})
_SEEDS_PROGRAM = "_seeds"
_ADD_TEST = "add_test"
_TAG_BEFORE_THE_TEST = "put the tag right before the command that declares the test, with its name written"
_CLEAN_ROOM = "Sala limpa"
_SECTION_END = re.compile(r"^\s{0,3}#{1,2}\s")
_ANY_HEADING = re.compile(r"^\s{0,3}#{1,6}\s")
_CLEAN_ROOM_MISSING = (
    "needs a '## Sala limpa' section with the clean-room checklist, or write that it does not apply (INV-16)"
)
_LOCKS_AND_TESTS = "Travas alteradas e testes removidos"
# Reports written before the template joined the two sections (slice 0) keep them apart; they are historical.
_LOCKS_AND_TESTS_APART = ("Travas alteradas", "Testes removidos")
_LOCKS_AND_TESTS_MISSING = (
    "needs a '## Travas alteradas e testes removidos' section: list the locks that changed and the tests removed or "
    "weakened, with the reason, or write 'nenhuma' and 'nenhum'"
)
# Each numbered step of the test of the owner has a row of its own in the table of what was run before (P-0083). The
# template has the table since the end of slice 9, so only the finished slices from the tenth on are checked. A list
# inside a step starts at least where the text of the step does, after '1. ', and its items are not steps.
_FIRST_SLICE_WITH_REHEARSAL = 10
_OWNER_TEST = "O que você deve testar"
_REHEARSAL = "O ensaio do seu teste"
_REHEARSAL_HEADING = re.compile(rf"^###\s+{_REHEARSAL}\s*$")
_SUBSECTION_END = re.compile(r"^\s{0,3}#{1,3}\s")
_STEP = re.compile(r"^ {0,2}(?P<number>\d+)[.)]\s")
_STEP_COLUMN = "passo"
_REHEARSAL_COLUMNS = frozenset({_STEP_COLUMN, "rodado antes?", "o que foi visto, ou por que não foi rodado"})
_ROW_OF_A_STEP = re.compile(r"^\**(?P<number>\d+)\.?\**$")
# Every session starts by reading the "Agora" of the STATUS, and Claude Code cuts a long text there (P-0085). It had
# 2,133 characters when the limit was set, in slice 10, and 14,797 at the end of slice 9, with five slices in it.
_STATUS = "docs/STATUS.md"
_NOW = "Agora"
_LONGEST_NOW = 3000
_STATUS_HISTORY = "Histórico"
# An item leaves the table when it is solved, and what tells how things are now, a document or the code, cites it no
# more (P-0085). The specs, the ADRs, the proposals and the history of the STATUS tell how things were, and may.
_DEBT_TABLE = "docs/TECH_DEBT.md"
_DEBT_ITEM = re.compile(r"\bTD-\d{4}\b")
GONE_ON_PURPOSE = frozenset({
    # The TD-0016 says that it is what was left of the TD-0006, which left when Tools/VisualProof came.
    ("docs/TECH_DEBT.md", "TD-0006"),
    # The tests of this check write them in their examples.
    ("scripts/checks/tests/test_docs_check.py", "TD-0001"),
    ("scripts/checks/tests/test_docs_check.py", "TD-0002"),
})
_PLACE_OF_THE_LIST = "scripts/checks/nexum_checks/docs_check.py"
# The files cited by path in the module pages and in the reference code of CONVENTIONS must exist (consolidation of
# 2026-12-11). Only a full path from the root with an extension counts: a folder may name a module still to come, and
# a path with "NNNN", "*" or "<...>" is a pattern, not a file.
_CITING_PAGES = ("docs/modules/", "docs/CONVENTIONS.md")
_CITED_FILE = re.compile(
    r"^(?:Engine|Kit|Games|Tools|tests|scripts|cmake|docs|specs|templates|third_party)/[^\s<>*{}]*\.[A-Za-z0-9]+$"
)
_PATTERN_MARK = "NNNN"
# The specs of the knowledge center are cited by their path there, not in this repository (docs/adr/0027-*.md).
_CENTRAL_SPECS = "docs/specs/"
# Faithful copies of documents that live in the knowledge center: their links point there (docs/referencia/README.md).
_EXTERNAL_COPIES = "docs/referencia/"
_EXTERNAL_COPIES_INDEX = "docs/referencia/README.md"


def is_external_copy(where: str) -> bool:
    return where.startswith(_EXTERNAL_COPIES) and where != _EXTERNAL_COPIES_INDEX


def run(root: Path) -> list[Finding]:
    findings: list[Finding] = []
    _check_links(root, findings)
    _check_cited_files(root, findings)
    _check_specs(root, findings)
    _check_status(root, findings)
    _check_adrs(root, findings)
    _check_tech_debt(root, findings)
    _check_gone_debts(root, findings)
    _check_proposals(root, findings)
    return findings


def _is_inside(root: Path, path: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
    except ValueError:
        return False
    return True


def _check_links(root: Path, findings: list[Finding]) -> None:
    for file in iter_files(root, ".md"):
        where = relative(root, file)
        if is_external_copy(where):
            continue
        for target, line in markdown.links(read_text(file)):
            if "://" in target or target.startswith("mailto:"):
                continue
            path_part, _, anchor = target.partition("#")
            resolved = file
            if path_part:
                decoded = unquote(path_part)
                resolved = root / decoded.lstrip("/") if decoded.startswith("/") else file.parent / decoded
            if not _is_inside(root, resolved):
                findings.append(Finding(NAME, where, f"line {line}: link '{target}' points outside the repository"))
            elif not resolved.exists():
                findings.append(Finding(NAME, where, f"line {line}: broken link '{target}'"))
            elif anchor and resolved.is_file() and resolved.suffix == ".md":
                if unquote(anchor) not in markdown.anchors(read_text(resolved)):
                    findings.append(
                        Finding(NAME, where, f"line {line}: anchor '#{anchor}' does not exist in "
                                             f"'{relative(root, resolved)}'")
                    )


def _check_cited_files(root: Path, findings: list[Finding]) -> None:
    for file in iter_files(root, ".md"):
        where = relative(root, file)
        if not where.startswith(_CITING_PAGES):
            continue
        for span, line in markdown.code_spans(read_text(file)):
            if not _CITED_FILE.match(span) or span.startswith(_CENTRAL_SPECS) or _PATTERN_MARK in span:
                continue
            if not (root / span).is_file():
                findings.append(
                    Finding(NAME, where, f"line {line}: the cited file '{span}' does not exist: write its path from "
                                         f"the repository root")
                )


def _required_spec_files(status: str) -> tuple[str, ...]:
    if status == "em-andamento":
        return ("spec.md", "plan.md", "tasks.md")
    if status == "concluida":
        return ("spec.md", "plan.md", "tasks.md", "report.md")
    return ("spec.md", "plan.md")


def _is_test_source(root: Path, file: Path) -> bool:
    parts = file.relative_to(root).parts
    return file.name == _BUILD_FILE or parts[0] == "tests" or "Tests" in parts or parts[:3] == _CHECK_TESTS


def _is_cmake(file: Path) -> bool:
    return file.name == _BUILD_FILE or file.suffix == ".cmake"


@dataclass(frozen=True)
class TaggedTest:
    """A tag that a test file carries; in a CMake file, with the line of the comment that holds it."""

    file: Path
    where: str
    tag: str
    line: int = 0

    @property
    def place(self) -> str:
        """The path, with the line in a CMake file, because one file may declare many tests."""
        return f"{self.where}:{self.line}" if self.line else self.where


def _tagged_tests(root: Path, findings: list[Finding]) -> list[TaggedTest]:
    """The criterion tags that the tests carry, as '[NNNN-CA-xx]', each with its file (P-0024).

    A C++ test carries the tag in its name, and any mention in the file counts. A Python test opens its docstring with
    it: the ast module tells that docstring from the strings of the examples, and the tests of the checks are full of
    those. A CMake test, declared in a script of the test folders or in any CMakeLists.txt, keeps it in a comment that
    has only tags, outside the strings. Among words it would count for nothing in silence, so it is refused (P-0082).
    """
    tagged: list[TaggedTest] = []
    for file in iter_files(root, ".cpp", ".py", ".cmake", _BUILD_FILE):
        if not _is_test_source(root, file):
            continue
        where = relative(root, file)
        text = read_text(file)
        if file.suffix == ".py":
            try:
                tagged.extend([TaggedTest(file, where, tag) for tag in sorted(python_test_tags(text))])
            except (SyntaxError, ValueError) as error:
                findings.append(Finding(NAME, where, f"the tags of its tests cannot be read: {error}"))
        elif _is_cmake(file):
            for line, tags, is_alone in _cmake_tag_comments(text):
                if is_alone:
                    tagged.extend(TaggedTest(file, where, tag, line) for tag in tags)
                else:
                    findings.append(Finding(
                        NAME, where,
                        f"line {line}: the tag {', '.join(tags)} shares its comment with other words, so it counts for "
                        "no test: leave only tags in the comment right before the command that declares the test, and "
                        "write the words in another one",
                    ))
        else:
            tagged.extend(TaggedTest(file, where, tag) for tag in sorted(set(_TAG.findall(text))))
    return tagged


def python_test_tags(text: str) -> set[str]:
    """The tags that open the docstring of a test function (named 'test...'). Raises SyntaxError for invalid Python."""
    with warnings.catch_warnings():
        # Invalid escapes in a string are only a warning; they do not change where the docstrings are.
        warnings.simplefilter("ignore")
        tree = ast.parse(text)
    tags: set[str] = set()
    for node in ast.walk(tree):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)) and node.name.startswith("test"):
            match = _TAG.match(ast.get_docstring(node) or "")
            if match:
                tags.add(match.group())
    return tags


def _cmake_tag_comments(text: str) -> Iterator[tuple[int, list[str], bool]]:
    """Each line comment of a CMake file, outside its strings and brackets, that has a tag: its line, its tags and
    whether it has nothing else."""
    for line, comment in line_comments(text):
        tags = sorted(set(_TAG.findall(comment)))
        if tags:
            yield line, tags, not _TAG.sub("", comment).strip()


def _check_specs(root: Path, findings: list[Finding]) -> None:
    specs = root / "specs"
    if not specs.is_dir():
        return
    tagged = _tagged_tests(root, findings)
    fuzz_targets = _declared_fuzz_targets(root)
    for folder in sorted(entry for entry in specs.iterdir() if entry.is_dir()):
        _check_spec_folder(folder, tagged, fuzz_targets, findings)


def _check_spec_folder(folder: Path, tagged: list[TaggedTest], fuzz_targets: list[re.Pattern[str]],
                       findings: list[Finding]) -> None:
    where = f"specs/{folder.name}"
    if not _SPEC_FOLDER.match(folder.name):
        findings.append(Finding(NAME, where, "spec folders must be named NNNN-name-in-kebab-case"))
        return
    spec_file = folder / "spec.md"
    if not spec_file.is_file():
        findings.append(Finding(NAME, where, "spec.md is missing"))
        return

    number = folder.name[:4]
    spec_where = f"{where}/spec.md"
    text = read_text(spec_file)
    front_matter = markdown.read_front_matter(text)
    if front_matter.get("id") != number:
        findings.append(Finding(NAME, spec_where, f"front matter 'id' must be {number}"))
    if not front_matter.get("titulo"):
        findings.append(Finding(NAME, spec_where, "front matter 'titulo' is missing"))

    status = front_matter.get("status", "")
    if status not in SPEC_STATUSES:
        findings.append(Finding(NAME, spec_where, f"front matter 'status' must be one of: {', '.join(SPEC_STATUSES)}"))
        return
    for required in _required_spec_files(status):
        if not (folder / required).is_file():
            findings.append(Finding(NAME, where, f"status '{status}' requires {required}"))

    criteria = [match.group("id") for line in markdown.prose_lines(text) if (match := _CRITERION.match(line))]
    for duplicate in sorted({item for item in criteria if criteria.count(item) > 1}):
        findings.append(Finding(NAME, spec_where, f"acceptance criterion {duplicate} is defined more than once"))
    if status != "rascunho" and not criteria:
        findings.append(Finding(NAME, spec_where, "an approved spec needs at least one acceptance criterion (- CA-01: ...)"))
    if status != "rascunho" and not has_section(text, _VISUAL_PROOF):
        findings.append(Finding(NAME, spec_where, _VISUAL_PROOF_MISSING))

    plan = folder / "plan.md"
    if status != "rascunho" and plan.is_file():
        plan_where = f"{where}/plan.md"
        plan_text = read_text(plan)
        _check_plan(plan_where, plan_text, findings)
        if status == "concluida":
            _check_fuzz_targets(plan_where, plan_text, fuzz_targets, findings)
            if int(number) >= _FIRST_SLICE_WITH_CITED_PROGRAMS:
                _check_tagged_programs(number, plan_where, plan_text, tagged, findings)
        tasks = folder / "tasks.md"
        if status == "em-andamento" and tasks.is_file():
            _check_criteria_with_tasks_done(number, where, set(criteria), plan_text, read_text(tasks), tagged, findings)

    report = folder / "report.md"
    if status == "concluida" and report.is_file():
        report_text = read_text(report)
        tags = {test.tag for test in tagged}
        _check_criteria_proof(number, f"{where}/report.md", sorted(set(criteria)), report_text, tags, findings)
        if not has_section(report_text, _VISUAL_PROOF):
            findings.append(Finding(NAME, f"{where}/report.md", _VISUAL_PROOF_MISSING))
        if not has_section(report_text, _CLEAN_ROOM):
            findings.append(Finding(NAME, f"{where}/report.md", _CLEAN_ROOM_MISSING))
        if not has_locks_and_tests(report_text):
            findings.append(Finding(NAME, f"{where}/report.md", _LOCKS_AND_TESTS_MISSING))
        if int(number) >= _FIRST_SLICE_WITH_REHEARSAL:
            _check_rehearsal(f"{where}/report.md", report_text, findings)


def _check_plan(where: str, text: str, findings: list[Finding]) -> None:
    """The clean room of an approved plan: the sources, the check of each description, and no open question."""
    if not has_section(text, _CENTRAL_SOURCES):
        findings.append(Finding(NAME, where, _CENTRAL_SOURCES_MISSING))
    if not has_section(text, _SUFFICIENCY):
        findings.append(Finding(NAME, where, _SUFFICIENCY_MISSING))
    for number, line in enumerate(markdown.prose_lines(text), start=1):
        match = _OPEN_QUESTIONS.match(line)
        if match and not _NO_OPEN_QUESTIONS.match(match.group("answer")):
            findings.append(Finding(
                NAME, where,
                f"line {number}: an approved plan still has open questions for the knowledge center: ask them "
                "before the approval, or write 'Perguntas abertas para a central: nenhuma'",
            ))


def _check_fuzz_targets(where: str, text: str, declared: list[re.Pattern[str]], findings: list[Finding]) -> None:
    """Each name of the column 'Alvo de fuzzing' of the tables of the section 'Dados de fora (INV-12)' is in the build.

    The section takes its subsections in, as in has_section. A name is the code of a cell of that column; a cell
    without code ('nenhum') names no target, and code in the other columns, sections or code blocks is not read.
    """
    for number, header, cells in _section_rows(text, _OUTSIDE_DATA):
        if _FUZZ_TARGET_COLUMN not in header:
            continue
        column = header.index(_FUZZ_TARGET_COLUMN)
        if column >= len(cells):
            continue
        for match in _CODE_SPAN.finditer(cells[column]):
            name = match.group("text").strip()
            if not any(pattern.fullmatch(name) for pattern in declared):
                findings.append(Finding(
                    NAME, where,
                    f"line {number}: the fuzz target '{name}' of the table 'Dados de fora (INV-12)' is not declared "
                    f"by any {_FUZZ_TARGET_COMMAND}( of a CMakeLists.txt: add the target to the build, or fix its "
                    "name in the plan",
                ))


def _section_rows(text: str, section: re.Pattern[str],
                  end: re.Pattern[str] = _SECTION_END) -> Iterator[tuple[int, list[str], list[str]]]:
    """Each row of data of the tables of a section, with its line, the header of its table in lower case and its cells.

    The section takes its subsections in, as in has_section; one that is a subsection itself says where it ends. The
    prose has no inline code, so the cells, code included, come from the line itself; a table inside a code block is
    not read.
    """
    inside = False
    header: list[str] = []
    row = 0
    for number, (prose, line) in enumerate(zip(markdown.prose_lines(text), markdown.split_lines(text)), start=1):
        if end.match(prose):
            inside, row = bool(section.match(prose)), 0
            continue
        if not inside or not prose.strip().startswith("|"):
            row = 0
            continue
        row += 1
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if row == 1:
            header = [cell.lower() for cell in cells]
        elif row > 2:
            yield number, header, cells


def _check_criteria_with_tasks_done(number: str, where: str, criteria: set[str], plan: str, tasks: str,
                                    tagged: list[TaggedTest], findings: list[Finding]) -> None:
    """During a slice, the questions of its end for each criterion whose tasks are all done (P-0082): each of its tags
    is where the plan says, and there is one, unless the plan proves the criterion by hand."""
    tags = {criterion: f"[{number}-{criterion}]" for criterion in criteria & _criteria_with_tasks_done(tasks)}
    own = [test for test in tagged if test.tag in tags.values()]
    _check_tagged_programs(number, f"{where}/plan.md", plan, own, findings)
    proofs = _proofs(plan)
    for criterion, tag in sorted(tags.items()):
        cells = proofs.get(criterion, [])
        is_proven_by_hand = bool(cells) and all(cell.lower().startswith(_MANUAL_PROOF) for cell in cells)
        if not is_proven_by_hand and all(test.tag != tag for test in own):
            findings.append(Finding(
                NAME, f"{where}/tasks.md",
                f"{criterion} has no proof: every task that cites it is done, but no test carries the tag {tag}: put "
                f"the tag in a test that the row of {criterion} in the table 'Testes' of the plan cites, or start its "
                f"column 'Como é provado' with '{_MANUAL_PROOF}', which leaves the proof for the report (P-0082)",
            ))


def _criteria_with_tasks_done(tasks: str) -> set[str]:
    """The criteria that tasks cite, all of them done. A task cites the criterion that it starts, and not only the one
    that it ends, so a criterion waits for its last task. Only the first line of a task cites, and its code does not:
    the lines under it tell the result."""
    done: dict[str, bool] = {}
    for line in markdown.prose_lines(tasks):
        task = _TASK.match(line)
        if task:
            for criterion in _CRITERION_ID.findall(task.group("text")):
                done[criterion] = done.get(criterion, True) and task.group("mark") == _DONE
    return {criterion for criterion, is_done in done.items() if is_done}


def _check_tagged_programs(number: str, where: str, plan: str, tagged: list[TaggedTest],
                           findings: list[Finding]) -> None:
    """Each tag of the slice is in a test whose program the row of its criterion in the table 'Testes' cites (P-0050).

    A test that only helps a criterion takes a comment instead of the tag: otherwise the criterion looks proven where it
    is not, as by a test that runs in the CI in the place of one that the CI skips.
    """
    cited = _cited_programs(plan)
    own = f"[{number}-"
    for test in tagged:
        if not test.tag.startswith(own):
            continue
        criterion = test.tag[len(own):-1]
        carries = f"{criterion}: the test '{test.place}' carries the tag {test.tag}"
        programs, reason = _test_programs(test)
        if reason:
            findings.append(Finding(NAME, where, f"{carries}, but its program cannot be found: {reason}"))
        for names in programs:
            if cited.get(criterion, set()).isdisjoint(names):
                findings.append(Finding(
                    NAME, where,
                    f"{carries}, but the row of {criterion} in the table 'Testes' does not cite its program "
                    f"'{names[0]}' in the column 'Como é provado': cite the program there, between backticks, or take "
                    "the tag out of the test and write in a comment which criterion it helps (P-0050)",
                ))


def _cited_programs(plan: str) -> dict[str, set[str]]:
    """The code that the proofs of each criterion cite (P-0050)."""
    return {
        criterion: {match.group("text").strip() for cell in cells for match in _CODE_SPAN.finditer(cell)}
        for criterion, cells in _proofs(plan).items()
    }


def _proofs(plan: str) -> dict[str, list[str]]:
    """The cells of the column 'Como é provado' of the table 'Testes' for each criterion.

    A row stands for each criterion of its column 'Critério' ('CA-07, CA-08' for both). The other columns, the other
    sections and the code blocks prove nothing.
    """
    proofs: dict[str, list[str]] = {}
    for _, header, cells in _section_rows(plan, _TESTS):
        if _CRITERION_COLUMN not in header or _PROOF_COLUMN not in header:
            continue
        criteria, proof = header.index(_CRITERION_COLUMN), header.index(_PROOF_COLUMN)
        if max(criteria, proof) >= len(cells):
            continue
        for criterion in _CRITERION_ID.findall(cells[criteria]):
            proofs.setdefault(criterion, []).append(cells[proof])
    return proofs


def _test_programs(test: TaggedTest) -> tuple[list[tuple[str, ...]], str]:
    """Each program of a tagged test, with the names a plan may cite it by, or why none can be found (P-0050).

    A Python test is cited by its path. A C++ test is in each nexum_add_tests(, nexum_add_fuzz_target( (cited by the
    name of the target or by its program '_seeds') and target_sources( of the CMakeLists.txt of its folder that cites
    the file by its name. A tag in a comment of a CMake file stands for the first argument of the first command after
    it, the name of the test, as in muclient_add_run_test( (in an add_test(, the name after NAME). A name built from
    variables is not written, and names no program.
    """
    if test.file.suffix == ".py":
        return [(test.where,)], ""
    if _is_cmake(test.file):
        return _program_after_the_comment(test)
    return _programs_citing_the_file(test)


def _program_after_the_comment(test: TaggedTest) -> tuple[list[tuple[str, ...]], str]:
    following = next((command for command in commands(read_text(test.file)) if command.line > test.line), None)
    if following is None:
        return [], f"no command follows the comment with the tag: {_TAG_BEFORE_THE_TEST}"
    arguments = following.arguments
    if following.name == _ADD_TEST and len(arguments) > 1 and arguments[0].text == "NAME":
        arguments = arguments[1:]
    if not arguments or not _is_written(arguments[0].text):
        return [], (
            f"the first command after the comment with the tag, {following.name}(, does not write the name of a test: "
            f"{_TAG_BEFORE_THE_TEST}"
        )
    return [(arguments[0].text,)], ""


def _programs_citing_the_file(test: TaggedTest) -> tuple[list[tuple[str, ...]], str]:
    build = test.file.parent / _BUILD_FILE
    programs: list[tuple[str, ...]] = []
    for command in commands(read_text(build) if build.is_file() else ""):
        if command.name not in _TEST_PROGRAM_COMMANDS or not command.arguments:
            continue
        name = command.arguments[0].text
        if not _is_written(name) or all(argument.text != test.file.name for argument in command.arguments[1:]):
            continue
        programs.append((name, f"{name}{_SEEDS_PROGRAM}") if command.name == _FUZZ_TARGET_COMMAND else (name,))
    if programs:
        return programs, ""
    return [], (
        f"no nexum_add_tests(, nexum_add_fuzz_target( or target_sources( of the CMakeLists.txt of its folder cites "
        f"'{test.file.name}' for a program whose name is written: declare the program and the file with their names "
        "written, without variables"
    )


def _is_written(name: str) -> bool:
    """Whether a name of CMake is written in full, without a variable ('${...}') or a generator expression ('$<...>')."""
    return bool(name) and "$" not in name


def _declared_fuzz_targets(root: Path) -> list[re.Pattern[str]]:
    """The name of each nexum_add_fuzz_target( of the CMakeLists.txt files, outside their comments and strings.

    A name built from a variable, as 'muonline_${target}' in the loop over the readers of the MU module, stands for
    each word that a foreach of the same file lists ('frame_reader' in "FrameReader;frame_reader") and nothing else:
    not the loop variable, a keyword of foreach, a comment or the list of another file.
    """
    declared: list[re.Pattern[str]] = []
    for file in iter_files(root, _BUILD_FILE):
        found = list(commands(read_text(file)))
        words = sorted({
            word
            for command in found if command.name == "foreach"
            for argument in command.arguments[1:]
            for word in argument.text.split(";")
            if _LOOP_WORD.fullmatch(word) and word not in _LOOP_KEYWORDS
        })
        # A variable with no word to stand for matches nothing: '(?!)' never matches.
        value = f"(?:{'|'.join(map(re.escape, words))})" if words else "(?!)"
        for command in found:
            if command.name == _FUZZ_TARGET_COMMAND and command.arguments:
                parts = _CMAKE_VARIABLE.split(command.arguments[0].text)
                declared.append(re.compile(value.join(map(re.escape, parts))))
    return declared


def _section_lines(text: str, title: str) -> range:
    """The index of each line under the heading '## title', up to the next heading of the same level or above.

    The subsections are part of it. Without the section, there is no line.
    """
    heading = re.compile(rf"^##\s+{re.escape(title)}\s*$")
    lines = markdown.prose_lines(text)
    start = next((index for index, line in enumerate(lines) if heading.match(line)), len(lines)) + 1
    end = next((index for index in range(start, len(lines)) if _SECTION_END.match(lines[index])), len(lines))
    return range(start, end)


def has_section(text: str, title: str) -> bool:
    """The '## title' section must exist and say something, even if only that it does not apply."""
    lines = markdown.prose_lines(text)
    return any(lines[index].strip() and not _ANY_HEADING.match(lines[index]) for index in _section_lines(text, title))


def has_locks_and_tests(report: str) -> bool:
    """The report says which locks changed and which tests were removed, so neither goes unnoticed."""
    return has_section(report, _LOCKS_AND_TESTS) or all(has_section(report, title) for title in _LOCKS_AND_TESTS_APART)


def _check_criteria_proof(
    number: str, where: str, criteria: list[str], report: str, tags: set[str], findings: list[Finding]
) -> None:
    lines = markdown.split_lines(report)
    for criterion in criteria:
        mentions = [line for line in lines if criterion in line]
        if not mentions:
            findings.append(Finding(NAME, where, f"{criterion} is not mentioned in the report"))
            continue
        tag = f"[{number}-{criterion}]"
        has_manual_check = any("manual" in line.lower() for line in mentions)
        if tag not in tags and not has_manual_check:
            findings.append(
                Finding(NAME, where, f"{criterion} has no proof: no test tagged {tag} and no manual verification in the report")
            )


def _check_rehearsal(where: str, report: str, findings: list[Finding]) -> None:
    """Each numbered step of the test of the owner has its own row in the table of what was run before it (P-0083).

    Two steps with the same number need two rows. The machine sees that a row is there and filled in, and not that it
    tells the truth. An optional case inside a step has no number of its own, so it stays with who writes the report.
    """
    rows = Counter(_rehearsed_steps(report))
    lines = markdown.prose_lines(report)
    is_rehearsal = False
    for index in _section_lines(report, _OWNER_TEST):
        if _SUBSECTION_END.match(lines[index]):
            is_rehearsal = bool(_REHEARSAL_HEADING.match(lines[index]))
        step = _STEP.match(lines[index])
        if step is None or is_rehearsal:
            continue
        number = int(step.group("number"))
        if rows[number] > 0:
            rows[number] -= 1
            continue
        findings.append(Finding(
            NAME, where,
            f"line {index + 1}: the step {number} of '## {_OWNER_TEST}' has no row of its own, with every cell filled "
            f"in, in the table of '### {_REHEARSAL}': add a row with only '{number}' in the column 'Passo', which says "
            "whether the step was run before and what was seen, or why it was not run. The columns are the ones of "
            "templates/report.md (P-0083)",
        ))


def _rehearsed_steps(report: str) -> Iterator[int]:
    """The step of each row of the table of the rehearsal that names only a step ('3', and not '3, the optional case')
    and has something in every column."""
    for _, header, cells in _section_rows(report, _REHEARSAL_HEADING, _SUBSECTION_END):
        if not _REHEARSAL_COLUMNS <= set(header) or len(cells) < len(header):
            continue
        step = _ROW_OF_A_STEP.match(cells[header.index(_STEP_COLUMN)])
        if step and all(any(map(str.isalnum, cell)) for cell in cells[:len(header)]):
            yield int(step.group("number"))


def _check_status(root: Path, findings: list[Finding]) -> None:
    where = _STATUS
    file = root / _STATUS
    if not file.is_file():
        findings.append(Finding(NAME, where, "the file is missing"))
        return
    text = read_text(file)
    front_matter = markdown.read_front_matter(text)
    if not front_matter.get("fase"):
        findings.append(Finding(NAME, where, "front matter 'fase' is missing"))
    lines = markdown.split_lines(text)
    size = len("\n".join(lines[index] for index in _section_lines(text, _NOW)).strip())
    if size > _LONGEST_NOW:
        findings.append(Finding(
            NAME, where,
            f"'## {_NOW}' has {size} characters, and the most is {_LONGEST_NOW}, because every session starts by "
            "reading it: leave only the slice in progress or the last one, the next one and the warnings that still "
            "hold. What a slice delivered goes to 'Concluídas', in docs/ROADMAP.md, and to its report (P-0085)",
        ))
    spec = front_matter.get("spec-atual", "")
    if not spec:
        return
    if not _SPEC_NUMBER.match(spec):
        findings.append(Finding(NAME, where, "'spec-atual' must be a four-digit number or empty"))
    elif not list((root / "specs").glob(f"{spec}-*")):
        findings.append(Finding(NAME, where, f"'spec-atual' is {spec}, but there is no specs/{spec}-* folder"))


def _check_adrs(root: Path, findings: list[Finding]) -> None:
    folder = root / "docs" / "adr"
    if not folder.is_dir():
        return
    adrs: dict[int, str] = {}
    for file in sorted(folder.glob("*.md")):
        if file.name == "README.md":
            continue
        match = _ADR_FILE.match(file.name)
        if not match:
            findings.append(Finding(NAME, f"docs/adr/{file.name}", "ADR files must be named NNNN-name-in-kebab-case.md"))
        elif int(match.group("number")) in adrs:
            findings.append(Finding(NAME, f"docs/adr/{file.name}", "another ADR already uses this number"))
        else:
            adrs[int(match.group("number"))] = file.name

    expected = 1
    for number in sorted(adrs):
        name = adrs[number]
        if number != expected:
            findings.append(Finding(NAME, f"docs/adr/{name}", f"ADR numbers must have no gaps: expected {expected:04d}"))
        expected = number + 1
        _check_adr_front_matter(folder / name, adrs, findings)

    index_file = folder / "README.md"
    index = read_text(index_file) if index_file.is_file() else ""
    for name in adrs.values():
        if f"({name})" not in index:
            findings.append(Finding(NAME, "docs/adr/README.md", f"the ADR index does not link to {name}"))


def _check_adr_front_matter(file: Path, adrs: dict[int, str], findings: list[Finding]) -> None:
    where = f"docs/adr/{file.name}"
    front_matter = markdown.read_front_matter(read_text(file))
    if front_matter.get("id") != file.name[:4]:
        findings.append(Finding(NAME, where, f"front matter 'id' must be {file.name[:4]}"))
    if not front_matter.get("titulo"):
        findings.append(Finding(NAME, where, "front matter 'titulo' is missing"))
    status = front_matter.get("status", "")
    if status not in ADR_STATUSES:
        findings.append(Finding(NAME, where, f"front matter 'status' must be one of: {', '.join(ADR_STATUSES)}"))
    elif status == "substituida":
        replacement = front_matter.get("substituida-por", "")
        if not replacement.isdigit() or int(replacement) not in adrs:
            findings.append(Finding(NAME, where, "a replaced ADR needs 'substituida-por' with the number of an existing ADR"))


def _check_tech_debt(root: Path, findings: list[Finding]) -> None:
    where = _DEBT_TABLE
    finished = _finished_slices(root)
    for number, item, destination in _debt_rows(root):
        if not _DEBT_DESTINATION.match(destination):
            findings.append(
                Finding(
                    NAME, where,
                    f"line {number}: every item needs a destination like 'fatia 3' or 'M2' (found '{destination}')",
                )
            )
            continue
        reason = _passed_destination(destination, finished)
        if reason:
            findings.append(
                Finding(NAME, where, f"line {number}: {item} points to '{destination}', but {reason}: {_STILL_TO_COME}")
            )


def _check_gone_debts(root: Path, findings: list[Finding]) -> None:
    """What tells how things are now cites no provisional item that already left the table (P-0085).

    Every file is read, whatever its type, so that a new kind of file is not left out in silence.
    """
    items = {item for _, item, _ in _debt_rows(root)}
    for file in iter_files(root):
        text = read_text(file)
        if not _DEBT_ITEM.search(text):
            continue
        where = relative(root, file)
        if _tells_how_things_were(where):
            continue
        known = items | _gone_on_purpose(where)
        history = _section_lines(text, _STATUS_HISTORY) if where == _STATUS else range(0)
        for index, line in enumerate(markdown.split_lines(text)):
            if index in history:
                continue
            for item in sorted(set(_DEBT_ITEM.findall(line)) - known):
                findings.append(Finding(
                    NAME, where,
                    f"line {index + 1}: {item} is not in the table of {_DEBT_TABLE}, which an item leaves when it is "
                    "solved: say how it is now, without the item, or cite the proposal, the ADR or the report that "
                    "tells how it was solved (P-0085)",
                ))


def _gone_on_purpose(where: str) -> set[str]:
    """The items that a file cites on purpose. This one has the list, so it cites every item of it."""
    return {item for place, item in GONE_ON_PURPOSE if where in (place, _PLACE_OF_THE_LIST)}


def _tells_how_things_were(where: str) -> bool:
    folder, _, name = where.rpartition("/")
    return (where.startswith("specs/") or where == "docs/PROPOSALS.md" or is_external_copy(where)
            or (folder == "docs/adr" and bool(_ADR_FILE.match(name))))


def _debt_rows(root: Path) -> Iterator[tuple[int, str, str]]:
    """Each row of the table of the provisional items, with its line, its item and its destination."""
    file = root / _DEBT_TABLE
    if not file.is_file():
        return
    column: int | None = None
    id_column = 0
    row = 0
    for number, line in enumerate(markdown.prose_lines(read_text(file)), start=1):
        trimmed = line.strip()
        if not trimmed.startswith("|"):
            column = None
            row = 0
            continue
        row += 1
        cells = [cell.strip() for cell in trimmed.strip("|").split("|")]
        if row == 1:
            lowered = [cell.lower() for cell in cells]
            column = lowered.index("destino") if "destino" in lowered else None
            id_column = lowered.index("id") if "id" in lowered else 0
        elif row > 2 and column is not None:
            item = cells[id_column] if id_column < len(cells) else ""
            yield number, item, cells[column] if column < len(cells) else ""


def _finished_slices(root: Path) -> dict[int, str]:
    """The number of each slice whose spec has the status 'concluida', with the path of that spec."""
    specs = root / "specs"
    if not specs.is_dir():
        return {}
    finished: dict[int, str] = {}
    for folder in sorted(entry for entry in specs.iterdir() if entry.is_dir() and _SPEC_FOLDER.match(entry.name)):
        spec_file = folder / "spec.md"
        if spec_file.is_file() and markdown.read_front_matter(read_text(spec_file)).get("status") == "concluida":
            finished.setdefault(int(folder.name[:4]), f"specs/{folder.name}/spec.md")
    return finished


def _passed_destination(destination: str, finished: dict[int, str]) -> str:
    """Why a destination already passed, or an empty text when it is still to come."""
    slice_match = _DEBT_SLICE.match(destination)
    if slice_match and int(slice_match.group("number")) in finished:
        return f"that slice is already finished ({finished[int(slice_match.group('number'))]} has status 'concluida')"
    milestone = _DEBT_MILESTONE.match(destination)
    if milestone and int(milestone.group("number")) in _CLOSED_MILESTONES:
        return f"milestone M{int(milestone.group('number'))} is already closed"
    return ""


def _check_proposals(root: Path, findings: list[Finding]) -> None:
    where = "docs/PROPOSALS.md"
    file = root / "docs" / "PROPOSALS.md"
    if not file.is_file():
        return
    seen: set[str] = set()
    current: str | None = None
    has_status = False

    def close() -> None:
        if current is not None and not has_status:
            findings.append(Finding(NAME, where, f"{current} needs a '- Status:' line with one of: {', '.join(PROPOSAL_STATUSES)}"))

    for line in markdown.prose_lines(read_text(file)):
        heading = _PROPOSAL_HEADING.match(line)
        if heading:
            close()
            current = heading.group("id")
            has_status = False
            if current in seen:
                findings.append(Finding(NAME, where, f"{current} is used more than once"))
            seen.add(current)
        elif line.lstrip().startswith("#"):
            close()
            current = None
        else:
            status = _PROPOSAL_STATUS.match(line)
            if current is not None and status and status.group("value") in PROPOSAL_STATUSES:
                has_status = True
    close()
