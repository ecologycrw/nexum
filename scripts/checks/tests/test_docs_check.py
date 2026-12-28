import shutil
import unittest

from support import CHECKS_FOLDER, TempRepositoryTest

from nexum_checks import docs_check

STATUS = "---\nfase: preparacao\nspec-atual:\n---\n\n# Status\n"
ADR = "---\nid: {id}\ntitulo: A decision\nstatus: {status}\nsubstituida-por: {by}\n---\n\n# ADR\n"
VISUAL_PROOF = "\n## Prova visual\n\nNão se aplica.\n"
CENTRAL_SOURCES = "## Fontes da central usadas\n\nNenhuma: a fatia não implementa comportamento do MU.\n"
SUFFICIENCY = "\n## Suficiência das descrições\n\nNão se aplica.\n"
PLAN = f"# Plan\n\n{CENTRAL_SOURCES}{SUFFICIENCY}"
CHECKED_PLAN = (
    "# Plan\n\n## Fontes da central usadas\n\n| Andar | spec, seção I.13.8 | b53c704c6 |\n"
    "\n## Suficiência das descrições\n\n### Andar\n\n| Item | O que a descrição diz |\n|---|---|\n"
    "| Ordem dos passos | um passo por vez |\n\n{questions}\n\n## Riscos\n\nNenhum.\n"
)
OUTSIDE_DATA = (
    "\n## Dados de fora (INV-12)\n\n| Dado | Conferência do Nexum | Alvo de fuzzing |\n|---|---|---|\n{rows}"
    "\n## Testes\n\nNenhum.\n"
)
JSON_ROW = "| O texto do arquivo | o tamanho e o UTF-8, antes da biblioteca (`Engine/Core`) | `nexum_core_json` |\n"
FUZZ_TARGET_MISSING = (
    "[docs] specs/0001-first/plan.md: line {line}: the fuzz target '{name}' of the table 'Dados de fora (INV-12)' is not "
    "declared by any nexum_add_fuzz_target( of a CMakeLists.txt: add the target to the build, or fix its name in the "
    "plan"
)
READERS_LOOP = (
    'foreach(fuzzed IN ITEMS "FrameReader;frame_reader" "CharactersData;characters_data")\n'
    "    list(GET fuzzed 0 reader)\n"
    "    list(GET fuzzed 1 target)\n"
    "    nexum_add_fuzz_target(muonline_${target}\n"
    "        SOURCES ${reader}FuzzTest.cpp\n"
    '        SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/${reader}"\n'
    "        DEPS MuOnline)\n"
    "endforeach()\n"
)
CLEAN_ROOM = "\n## Sala limpa\n\nNão se aplica.\n"
LOCKS_AND_TESTS = "\n## Travas alteradas e testes removidos\n\n- Travas alteradas: nenhuma.\n- Testes removidos: nenhum.\n"


class DocsCheckTests(TempRepositoryTest):
    def setUp(self) -> None:
        super().setUp()
        self.write("docs/STATUS.md", STATUS)

    def spec(self, status: str, criteria: str = "- CA-01: Something works.\n", extra: tuple[str, ...] = (),
             visual_proof: str = VISUAL_PROOF, plan: str = PLAN) -> None:
        self.write("specs/0001-first/spec.md",
                   f"---\nid: 0001\ntitulo: First\nstatus: {status}\n---\n\n{criteria}{visual_proof}")
        self.write("specs/0001-first/plan.md", plan)
        for name in extra:
            self.write(f"specs/0001-first/{name}", "# File\n")

    def report(self, text: str, visual_proof: str = VISUAL_PROOF, clean_room: str = CLEAN_ROOM,
               locks_and_tests: str = LOCKS_AND_TESTS) -> None:
        self.write("specs/0001-first/report.md", f"{text}{visual_proof}{clean_room}{locks_and_tests}")

    def adr(self, number: str, status: str = "aceita", by: str = "") -> None:
        name = f"{number}-decision.md"
        self.write(f"docs/adr/{name}", ADR.format(id=number, status=status, by=by))
        index = self.root / "docs/adr/README.md"
        previous = index.read_text(encoding="utf-8") if index.exists() else ""
        self.write("docs/adr/README.md", f"{previous}[{number}]({name})\n")

    def run_check(self) -> list:
        return docs_check.run(self.root)

    def test_a_valid_repository_has_no_findings(self) -> None:
        self.assertEqual(self.run_check(), [])

    def test_a_broken_link_is_refused(self) -> None:
        self.write("README.md", "[a](docs/missing.md)\n")
        self.assert_refused(self.run_check(), "broken link")

    def test_a_link_outside_the_repository_is_refused(self) -> None:
        self.write("README.md", "[a](../../secret.md)\n")
        self.assert_refused(self.run_check(), "outside the repository")

    def test_a_broken_anchor_is_refused(self) -> None:
        self.write("docs/A.md", "# Real heading\n")
        self.write("README.md", "[a](docs/A.md#missing)\n")
        self.assert_refused(self.run_check(), "anchor '#missing'")

    def test_an_anchor_with_accents_and_dashes_is_accepted(self) -> None:
        self.write("docs/A.md", "## Conteúdo de terceiros\n## D-01 — Caminho B: engine do zero, em sala limpa\n")
        self.write("README.md", "[a](docs/A.md#conteúdo-de-terceiros) [b](docs/A.md#d-01--caminho-b-engine-do-zero-em-sala-limpa)\n")
        self.assertEqual(self.run_check(), [])

    def test_links_inside_code_are_ignored(self) -> None:
        self.write("README.md", "`[a](missing.md)`\n\n```text\n[b](missing.md)\n```\n")
        self.assertEqual(self.run_check(), [])

    def test_external_links_are_ignored(self) -> None:
        self.write("README.md", "[a](https://example.com/x.md) [b](mailto:a@example.com)\n")
        self.assertEqual(self.run_check(), [])

    def test_a_module_page_citing_a_missing_file_is_refused(self) -> None:
        self.write("Games/MuOnline/Tools/MuImport/Tests/CacheNamesTest.cpp", "// test\n")
        self.write("docs/modules/a.md", "The test (`Tools/MuImport/Tests/CacheNamesTest.cpp`).\n")
        self.assert_refused(self.run_check(), "line 1: the cited file 'Tools/MuImport/Tests/CacheNamesTest.cpp'")

    def test_a_module_page_citing_files_that_exist_is_accepted(self) -> None:
        self.write("Engine/Core/Public/Nexum/Core/Result.hpp", "// header\n")
        self.write("docs/modules/a.md", "See `Engine/Core/Public/Nexum/Core/Result.hpp`.\n")
        self.assertEqual(self.run_check(), [])

    def test_the_reference_code_of_conventions_is_checked(self) -> None:
        self.write("docs/CONVENTIONS.md", "| a pattern | `Engine/Core/Private/Gone.cpp` |\n")
        self.assert_refused(self.run_check(), "the cited file 'Engine/Core/Private/Gone.cpp'")

    def test_cited_paths_that_are_not_files_of_this_repository_are_ignored(self) -> None:
        self.write(
            "docs/modules/a.md",
            "The module `Engine/World` comes in M4; the central's `docs/specs/formatos/modelos-bmd.md`; the pattern "
            "`specs/NNNN-nome/spec.md`; the shaders `Engine/Render/Private/Shaders/*.hlsl`; the relative "
            "`Tests/CheckShaders.cmake`; and the command `muimport check <installation>`.\n",
        )
        self.assertEqual(self.run_check(), [])

    def test_cited_files_are_not_checked_inside_code_blocks_or_in_other_documents(self) -> None:
        self.write("docs/modules/a.md", "```text\n`Engine/Missing.cpp`\n```\n")
        self.write("docs/ARCHITECTURE.md", "The future `Engine/Vfx/Private/Vfx.cpp`.\n")
        self.assertEqual(self.run_check(), [])

    def test_the_copy_of_the_reference_spec_keeps_its_links_to_the_knowledge_center(self) -> None:
        self.write("docs/referencia/spec.md", "[a](../../../knowledge/x.md) [b](../../GLOSSARIO.md) [c](other.md)\n")
        self.assertEqual(self.run_check(), [])

    def test_links_into_the_copy_are_still_checked(self) -> None:
        self.write("docs/referencia/spec.md", "## Real heading\n")
        self.write("docs/A.md", "[a](referencia/spec.md#missing)\n")
        self.assert_refused(self.run_check(), "anchor '#missing'")

    def test_the_index_of_the_reference_folder_is_checked(self) -> None:
        self.write("docs/referencia/README.md", "[a](missing.md)\n")
        self.assert_refused(self.run_check(), "broken link")

    def test_a_spec_folder_needs_a_valid_name(self) -> None:
        self.write("specs/first/spec.md", "")
        self.assert_refused(self.run_check(), "NNNN-name-in-kebab-case")

    def test_a_spec_needs_a_known_status(self) -> None:
        self.spec("finished")
        self.assert_refused(self.run_check(), "front matter 'status'")

    def test_a_spec_id_must_match_the_folder(self) -> None:
        self.write("specs/0002-second/spec.md", "---\nid: 0001\ntitulo: A\nstatus: rascunho\n---\n")
        self.write("specs/0002-second/plan.md", "")
        self.assert_refused(self.run_check(), "'id' must be 0002")

    def test_an_approved_spec_needs_a_plan(self) -> None:
        self.write("specs/0001-first/spec.md", "---\nid: 0001\ntitulo: A\nstatus: aprovada\n---\n\n- CA-01: Works.\n")
        self.assert_refused(self.run_check(), "requires plan.md")

    def test_an_approved_spec_needs_criteria(self) -> None:
        self.spec("aprovada", criteria="No criteria here.\n")
        self.assert_refused(self.run_check(), "at least one acceptance criterion")

    def test_a_criterion_cannot_be_defined_twice(self) -> None:
        self.spec("aprovada", criteria="- CA-01: One.\n- CA-01: Two.\n")
        self.assert_refused(self.run_check(), "more than once")

    def test_a_spec_in_progress_needs_tasks(self) -> None:
        self.spec("em-andamento")
        self.assert_refused(self.run_check(), "requires tasks.md")

    def test_a_finished_spec_needs_a_report(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.assert_refused(self.run_check(), "requires report.md")

    def test_every_criterion_must_be_mentioned_in_the_report(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("Nothing here.\n")
        self.assert_refused(self.run_check(), "not mentioned in the report")

    def test_a_criterion_without_proof_is_refused(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | trust me |\n")
        self.assert_refused(self.run_check(), "has no proof")

    def test_a_tagged_test_of_any_layer_is_a_proof(self) -> None:
        for path in ("Engine/Core/Tests/ATest.cpp", "Kit/GridRpg/Tests/ATest.cpp", "Games/MuOnline/Tests/ATest.cpp",
                     "Games/MuOnline/Tools/MuImport/Tests/ATest.cpp", "Tools/VisualProof/Tests/ATest.cpp",
                     "tests/architecture/ATest.cpp"):
            with self.subTest(path=path):
                self.spec("concluida", extra=("tasks.md",))
                self.report("| CA-01 | test |\n")
                self.write(path, 'TEST_CASE("[0001-CA-01] it works") {}\n')
                self.assertEqual(self.run_check(), [])
                (self.root / path).unlink()

    def test_a_tag_outside_the_tests_is_not_a_proof(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | test |\n")
        self.write("Engine/Core/Private/A.cpp", "// [0001-CA-01]\n")
        self.assert_refused(self.run_check(), "has no proof")

    def test_a_test_of_another_slice_is_not_a_proof(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | test |\n")
        self.write("Engine/Core/Tests/ATest.cpp", 'TEST_CASE("[0002-CA-01] it works") {}\n')
        self.assert_refused(self.run_check(), "has no proof")

    def assert_proof(self, path: str, content: str) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | test |\n")
        self.write(path, content)
        self.assertEqual(self.run_check(), [])
        (self.root / path).unlink()

    def assert_no_proof(self, path: str, content: str) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | test |\n")
        self.write(path, content)
        self.assert_refused(self.run_check(), "CA-01 has no proof: no test tagged [0001-CA-01]")
        (self.root / path).unlink()

    def test_a_python_test_that_opens_its_docstring_with_the_tag_is_a_proof(self) -> None:
        """[0003-CA-04] The Python tests of each test folder, the checks' own included (P-0024)."""
        method = 'import unittest\n\nclass A(unittest.TestCase):\n    def test_it_works(self):\n        """{}"""\n'
        for path in ("scripts/checks/tests/test_a.py", "tests/hooks/test_a.py", "Tools/PacketGen/Tests/test_a.py",
                     "Games/MuOnline/Tools/MuImport/Tests/test_a.py"):
            with self.subTest(path=path):
                self.assert_proof(path, method.format("[0001-CA-01] It works.\n\n        More words."))
        for docstring in ("[0001-CA-01]", "\n        [0001-CA-01] Its text starts on the second line.\n        "):
            with self.subTest(docstring=docstring):
                self.assert_proof("tests/hooks/test_a.py", method.format(docstring))
        functions = ('def test_it_works():\n    """[0001-CA-01] A test outside a class."""\n',
                     'async def test_it_works():\n    """[0001-CA-01] An asynchronous test."""\n')
        for function in functions:
            with self.subTest(function=function):
                self.assert_proof("tests/hooks/test_a.py", function)

    def test_a_tag_in_an_example_of_a_python_test_is_not_a_proof(self) -> None:
        """[0003-CA-04] Only the docstring of a test counts: the tests of the checks write tags in their examples."""
        examples = {
            "a string": 'def test_it_works():\n    write("A.cpp", \'TEST_CASE("[0001-CA-01] x") {}\')\n',
            "a string first": 'def test_it_works():\n    x = "[0001-CA-01]"\n',
            "a second string": 'def test_it_works():\n    """It works."""\n    """[0001-CA-01] Not a docstring."""\n',
            "a comment": "def test_it_works():\n    # [0001-CA-01]\n    pass\n",
            "a docstring that does not open with it": 'def test_it_works():\n    """It works, [0001-CA-01]."""\n',
            "a docstring of the module": '"""[0001-CA-01] The module."""\n\ndef test_it_works():\n    pass\n',
            "a docstring of the class": 'class TestA:\n    """[0001-CA-01] The class."""\n',
            "a function that is not a test": 'def helper():\n    """[0001-CA-01] A helper."""\n',
            "a broken tag": 'def test_it_works():\n    """[0001-CA-1] It works."""\n',
        }
        for case, content in examples.items():
            with self.subTest(case=case):
                self.assert_no_proof("scripts/checks/tests/test_a.py", content)

    def test_a_cmake_test_with_the_tag_in_a_comment_of_its_own_is_a_proof(self) -> None:
        """[0003-CA-04] The CMake scripts of the test folders, such as the integration tests (P-0024)."""
        script = "# Runs the program and checks what it writes.\n{}\nexecute_process(COMMAND x)\n"
        for path in ("tests/integration/openmu/CheckA.cmake", "Engine/Core/Tests/CheckA.cmake"):
            with self.subTest(path=path):
                self.assert_proof(path, script.format("# [0001-CA-01]"))
        for comment in ("#[0001-CA-01]", "    #   [0001-CA-01]   ", 'message("a # b") # [0001-CA-01]',
                        "#[[ The bracket comment ends here. ]]\n# [0001-CA-01]"):
            with self.subTest(comment=comment):
                self.assert_proof("tests/support/CheckA.cmake", script.format(comment))

    def test_a_tag_in_an_example_of_a_cmake_test_is_not_a_proof(self) -> None:
        """[0003-CA-04] Only a comment with the tag alone counts, and never the text of a string or a bracket."""
        examples = {
            "a string": 'message("[0001-CA-01]")\n',
            "a comment inside a string": 'set(expected "line one\n# [0001-CA-01]\nline three")\n',
            "an escaped quote": 'set(expected "a \\" quote\n# [0001-CA-01]\n")\n',
            "a bracket argument": "set(expected [[\n# [0001-CA-01]\n]])\n",
            "a bracket argument with a level": "set(expected [==[\n]]\n# [0001-CA-01]\n]==])\n",
            "a bracket comment": "#[[\n# [0001-CA-01]\n]]\n",
            "a bracket comment with a level": "#[=[\n]]\n# [0001-CA-01]\n]=]\n",
            "a comment with more words": "# [0001-CA-01] The seed that fails on purpose.\n",
            "a comment that cites it": "# Proves [0001-CA-01].\n",
        }
        for case, content in examples.items():
            with self.subTest(case=case):
                self.assert_no_proof("tests/support/CheckA.cmake", content)

    def test_only_the_python_and_cmake_tests_of_the_test_folders_count(self) -> None:
        """[0003-CA-04] Scripts outside tests/, Tests/ and scripts/checks/tests/ are not tests (P-0024)."""
        python = 'def test_it_works():\n    """[0001-CA-01] It works."""\n'
        for path in ("scripts/checks/test_a.py", "scripts/test_a.py", "Tools/PacketGen/Private/test_a.py",
                     "Games/MuOnline/Tools/MuImport/Private/test_a.py", "docs/tests/test_a.py"):
            with self.subTest(path=path):
                self.assert_no_proof(path, python)
        for path in ("Games/MuOnline/App/CheckA.cmake", "Engine/Debug/A.cmake", "cmake/A.cmake"):
            with self.subTest(path=path):
                self.assert_no_proof(path, "# [0001-CA-01]\n")

    def test_a_python_test_that_cannot_be_read_is_refused(self) -> None:
        """[0003-CA-04] A test file the ast module cannot read is reported, never skipped in silence."""
        self.spec("aprovada")
        self.write("tests/hooks/test_a.py", 'def test_it_works(:\n    """[0001-CA-01] It works."""\n')
        self.assert_refused(self.run_check(), "tests/hooks/test_a.py: the tags of its tests cannot be read")

    def test_a_python_file_outside_the_test_folders_is_not_read(self) -> None:
        """[0003-CA-04] Only the test folders are read: a broken script elsewhere is not a matter of this check."""
        self.spec("aprovada")
        self.write("scripts/a.py", "def broken(:\n")
        self.assertEqual(self.run_check(), [])

    def test_a_manual_verification_is_a_proof(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n")
        self.assertEqual(self.run_check(), [])

    def test_a_draft_spec_can_leave_the_visual_proof_and_the_sources_for_later(self) -> None:
        self.spec("rascunho", visual_proof="", plan="# Plan\n")
        self.assertEqual(self.run_check(), [])
        self.spec("rascunho", plan=f"# Plan\n\n{CENTRAL_SOURCES}")
        self.assertEqual(self.run_check(), [])

    def test_an_approved_spec_needs_the_visual_proof_section(self) -> None:
        for status in ("aprovada", "em-andamento", "concluida"):
            with self.subTest(status=status):
                self.spec(status, extra=("tasks.md",), visual_proof="")
                self.assert_refused(self.run_check(), "spec.md: needs a '## Prova visual' section")

    def test_an_empty_visual_proof_section_is_refused(self) -> None:
        self.spec("aprovada", visual_proof="\n## Prova visual\n\n## Como o dono testa\n\nPassos.\n")
        self.assert_refused(self.run_check(), "needs a '## Prova visual' section")

    def test_a_section_may_be_split_into_subsections(self) -> None:
        self.spec("aprovada", visual_proof="\n## Prova visual\n\n### Cena\n\nO chão vazio.\n\n## Como o dono testa\n\nPassos.\n")
        self.assertEqual(self.run_check(), [])

    def test_a_section_with_only_empty_subsections_is_refused(self) -> None:
        self.spec("aprovada", visual_proof="\n## Prova visual\n\n### Cena\n\n## Como o dono testa\n\nPassos.\n")
        self.assert_refused(self.run_check(), "needs a '## Prova visual' section")

    def test_a_visual_proof_section_inside_a_code_block_does_not_count(self) -> None:
        self.spec("aprovada", visual_proof="\n```text\n## Prova visual\n\nNão se aplica.\n```\n")
        self.assert_refused(self.run_check(), "needs a '## Prova visual' section")

    def test_an_approved_plan_needs_the_sources_of_the_knowledge_center(self) -> None:
        for plan in (f"# Plan\n{SUFFICIENCY}", f"# Plan\n\n## Fontes da central usadas\n{SUFFICIENCY}"):
            with self.subTest(plan=plan):
                self.spec("aprovada", plan=plan)
                self.assert_refused(self.run_check(), "plan.md: needs a '## Fontes da central usadas' section")

    def test_an_approved_plan_needs_the_check_of_the_descriptions(self) -> None:
        for plan in (f"# Plan\n\n{CENTRAL_SOURCES}",
                     f"# Plan\n\n{CENTRAL_SOURCES}\n## Suficiência das descrições\n\n## Riscos\n\nNone.\n"):
            with self.subTest(plan=plan):
                self.spec("aprovada", plan=plan)
                self.assert_refused(self.run_check(), "plan.md: needs a '## Suficiência das descrições' section")

    def test_an_approved_plan_cannot_keep_open_questions_for_the_knowledge_center(self) -> None:
        for questions in ("Perguntas abertas para a central: em que ordem os passes são desenhados?",
                          "Perguntas abertas para a central:\n\n- em que ordem os passes são desenhados?"):
            with self.subTest(questions=questions):
                self.spec("aprovada", plan=CHECKED_PLAN.format(questions=questions))
                self.assert_refused(self.run_check(), "still has open questions for the knowledge center")

    def test_a_plan_without_open_questions_is_accepted(self) -> None:
        for answer in ("nenhuma", "Nenhuma.", "nenhuma"):
            with self.subTest(answer=answer):
                self.spec("aprovada", plan=CHECKED_PLAN.format(questions=f"Perguntas abertas para a central: {answer}"))
                self.assertEqual(self.run_check(), [])

    def test_a_draft_plan_can_keep_open_questions(self) -> None:
        self.spec("rascunho", plan=CHECKED_PLAN.format(questions="Perguntas abertas para a central: qual a ordem?"))
        self.assertEqual(self.run_check(), [])

    def test_open_questions_inside_a_code_block_are_only_an_example(self) -> None:
        questions = "Perguntas abertas para a central: nenhuma\n\n```text\nPerguntas abertas para a central: x?\n```"
        self.spec("aprovada", plan=CHECKED_PLAN.format(questions=questions))
        self.assertEqual(self.run_check(), [])

    def test_a_finished_report_needs_the_visual_proof_section(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n", visual_proof="")
        self.assert_refused(self.run_check(), "report.md: needs a '## Prova visual' section")

    def test_a_finished_report_needs_the_clean_room_section(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n", clean_room="")
        self.assert_refused(self.run_check(), "report.md: needs a '## Sala limpa' section")

    def test_a_finished_report_needs_the_locks_and_the_removed_tests(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n", locks_and_tests="")
        self.assert_refused(self.run_check(), "report.md: needs a '## Travas alteradas e testes removidos' section")

    def test_an_empty_section_of_locks_and_tests_is_refused(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n",
                    locks_and_tests="\n## Travas alteradas e testes removidos\n\n## Outra\n\nTexto.\n")
        self.assert_refused(self.run_check(), "Travas alteradas e testes removidos")

    def test_an_older_report_may_keep_the_locks_and_the_tests_apart(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        apart = "\n## Travas alteradas\n\nNenhuma.\n\n## Testes removidos\n\nNenhum.\n"
        self.report("| CA-01 | verificação manual: abri a janela |\n", locks_and_tests=apart)
        self.assertEqual(self.run_check(), [])

    def test_an_older_report_needs_both_sections(self) -> None:
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n", locks_and_tests="\n## Travas alteradas\n\nNenhuma.\n")
        self.assert_refused(self.run_check(), "Travas alteradas e testes removidos")

    def test_status_needs_a_phase(self) -> None:
        self.write("docs/STATUS.md", "---\nspec-atual:\n---\n")
        self.assert_refused(self.run_check(), "'fase' is missing")

    def test_status_must_point_to_an_existing_spec(self) -> None:
        self.write("docs/STATUS.md", "---\nfase: fatia\nspec-atual: 0007\n---\n")
        self.assert_refused(self.run_check(), "no specs/0007-* folder")

    def test_adr_numbers_cannot_have_gaps(self) -> None:
        self.adr("0001")
        self.adr("0003")
        self.assert_refused(self.run_check(), "expected 0002")

    def test_adr_needs_a_known_status(self) -> None:
        self.adr("0001", status="maybe")
        self.assert_refused(self.run_check(), "front matter 'status'")

    def test_a_replaced_adr_must_point_to_its_replacement(self) -> None:
        self.adr("0001", status="substituida", by="0009")
        self.assert_refused(self.run_check(), "substituida-por")

    def test_the_adr_index_must_list_every_adr(self) -> None:
        self.adr("0001")
        self.write("docs/adr/README.md", "empty\n")
        self.assert_refused(self.run_check(), "does not link to")

    def test_adr_file_names_must_be_ascii(self) -> None:
        self.write("docs/adr/0001-áudio.md", ADR.format(id="0001", status="aceita", by=""))
        self.assert_refused(self.run_check(), "NNNN-name-in-kebab-case.md")

    def debt(self, destination: str) -> None:
        self.write("docs/TECH_DEBT.md", f"| ID | Item | Destino |\n|---|---|---|\n| TD-0001 | Thing | {destination} |\n")

    def test_a_provisional_item_needs_a_destination(self) -> None:
        for destination in ("algum dia", "", "marco"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assert_refused(self.run_check(), "needs a destination")

    def test_a_provisional_item_can_point_to_a_slice_or_a_milestone(self) -> None:
        for destination in ("fatia 3", "fatia de escala", "M3", "M12"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assertEqual(self.run_check(), [])

    def finished_slice(self) -> None:
        """Slice 1 of the temporary repository is finished, with everything a finished slice needs."""
        self.spec("concluida", extra=("tasks.md",))
        self.report("| CA-01 | verificação manual: abri a janela |\n")

    def test_a_destination_in_a_finished_slice_is_refused(self) -> None:
        """[0006-CA-01] A slice whose spec is 'concluida' is no longer a destination: the item would be forgotten."""
        self.finished_slice()
        for destination in ("fatia 1", "Fatia 01"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assert_refused(
                    self.run_check(),
                    f"docs/TECH_DEBT.md: line 3: TD-0001 points to '{destination}', but that slice is already finished "
                    "(specs/0001-first/spec.md has status 'concluida'): move it to a slice or a milestone still to come",
                )

    def test_the_closed_milestone_m0_is_refused(self) -> None:
        """[0006-CA-01] M0 closed with slice 0, so an item cannot wait for it."""
        for destination in ("M0", "m0", "M00"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assert_refused(
                    self.run_check(),
                    f"docs/TECH_DEBT.md: line 3: TD-0001 points to '{destination}', but milestone M0 is already closed: "
                    "move it to a slice or a milestone still to come",
                )

    def test_the_closed_milestone_m1_is_refused(self) -> None:
        """M1 closed with slice 7, so an item cannot wait for it, and M10 is not M1."""
        for destination in ("M1", "m1", "M01"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assert_refused(
                    self.run_check(),
                    f"docs/TECH_DEBT.md: line 3: TD-0001 points to '{destination}', but milestone M1 is already closed: "
                    "move it to a slice or a milestone still to come",
                )
        self.debt("M10")
        self.assertEqual(self.run_check(), [])

    def test_the_closed_milestone_m2_is_refused(self) -> None:
        """M2 closed with slice 9, so an item cannot wait for it, and M3 still can have one."""
        for destination in ("M2", "m2", "M02"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assert_refused(
                    self.run_check(),
                    f"docs/TECH_DEBT.md: line 3: TD-0001 points to '{destination}', but milestone M2 is already closed: "
                    "move it to a slice or a milestone still to come",
                )
        self.debt("M3")
        self.assertEqual(self.run_check(), [])

    def test_a_destination_in_a_slice_still_to_come_is_accepted(self) -> None:
        """[0006-CA-01] Only a finished spec closes a slice: a draft, an approved one, one in progress, or none yet."""
        for status in ("rascunho", "aprovada", "em-andamento"):
            with self.subTest(status=status):
                self.spec(status, extra=("tasks.md",))
                self.debt("fatia 1")
                self.assertEqual(self.run_check(), [])
        self.finished_slice()
        for destination in ("fatia 2", "fatia de escala", "M3"):
            with self.subTest(destination=destination):
                self.debt(destination)
                self.assertEqual(self.run_check(), [])

    def test_only_the_destination_of_a_provisional_item_is_checked(self) -> None:
        """[0006-CA-01] The origin of an item and the destination of a proposal may name a finished slice (P-0042)."""
        self.finished_slice()
        self.write("docs/TECH_DEBT.md",
                   "| ID | Item | Destino | Origem |\n|---|---|---|---|\n| TD-0001 | Thing | M3 | fatia 1 |\n")
        self.write("docs/PROPOSALS.md", "### P-0001: Idea\n- Status: aceita\n- Destino: fatia 1\n")
        self.assertEqual(self.run_check(), [])

    def fuzzed_slice(self, status: str, outside_data: str = OUTSIDE_DATA.format(rows=JSON_ROW)) -> None:
        """Slice 1 with the table of the outside data in its plan; a finished one has its report too."""
        self.spec(status, extra=("tasks.md",), plan=PLAN + outside_data)
        if status == "concluida":
            self.report("| CA-01 | verificação manual: abri a janela |\n")

    def assert_fuzz_targets_missing(self, *missing: tuple[int, str]) -> None:
        """The findings are exactly these targets of the plan, each with its line, and nothing else."""
        expected = "\n".join(FUZZ_TARGET_MISSING.format(line=line, name=name) for line, name in missing)
        self.assertEqual(self.messages(self.run_check()), expected)

    def test_a_fuzz_target_missing_from_the_build_is_refused(self) -> None:
        """[0006-CA-02] A finished plan cites a fuzz target that no nexum_add_fuzz_target( of the build declares."""
        self.fuzzed_slice("concluida")
        self.assert_fuzz_targets_missing((15, "nexum_core_json"))
        builds = {
            "another target": ("Engine/Core/Tests/CMakeLists.txt",
                               "nexum_add_fuzz_target(nexum_core_parse_version\n    SOURCES A.cpp\n    SEEDS x)\n"),
            "a name that only starts the same": ("Engine/Core/Tests/CMakeLists.txt",
                                                 "nexum_add_fuzz_target(nexum_core_json_v2 SOURCES A.cpp)\n"
                                                 "nexum_add_fuzz_target(nexum_core SOURCES B.cpp)\n"),
            "another argument": ("Engine/Core/Tests/CMakeLists.txt",
                                 "nexum_add_fuzz_target(nexum_core_parse_version SOURCES nexum_core_json)\n"),
            "another command": ("Engine/Core/Tests/CMakeLists.txt", "nexum_add_tests(nexum_core_json SOURCES A.cpp)\n"),
            "a line comment": ("Engine/Core/Tests/CMakeLists.txt",
                               "# nexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)\n"),
            "a bracket comment": ("Engine/Core/Tests/CMakeLists.txt",
                                  "#[[\nnexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)\n]]\n"),
            "a string": ("Engine/Core/Tests/CMakeLists.txt",
                         'message("nexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)")\n'),
            "a file that is not a CMakeLists.txt": ("cmake/NexumFuzzing.cmake",
                                                    "nexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)\n"),
        }
        for case, (path, content) in builds.items():
            with self.subTest(case=case):
                file = self.write(path, content)
                self.assert_fuzz_targets_missing((15, "nexum_core_json"))
                file.unlink()

    def test_a_fuzz_target_declared_in_the_build_is_accepted(self) -> None:
        """[0006-CA-02] The first argument of a nexum_add_fuzz_target( of any CMakeLists.txt, however it is written."""
        self.fuzzed_slice("concluida")
        calls = {
            "a call over several lines": "nexum_add_fuzz_target(nexum_core_json\n    SOURCES JsonFuzzTest.cpp\n"
                                         '    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Json"\n'
                                         "    DEPS nexum_core)\n",
            "upper case and spaces": "NEXUM_ADD_FUZZ_TARGET ( nexum_core_json SOURCES A.cpp )\n",
            "a quoted name": 'nexum_add_fuzz_target("nexum_core_json" SOURCES A.cpp)\n',
            "inside a condition": "if(NEXUM_FUZZ)\n    nexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)\nendif()\n",
        }
        for case, call in calls.items():
            for path in ("CMakeLists.txt", "Engine/Core/Tests/CMakeLists.txt"):
                with self.subTest(case=case, path=path):
                    file = self.write(path, call)
                    self.assertEqual(self.run_check(), [])
                    file.unlink()

    def test_every_fuzz_target_of_the_table_is_checked(self) -> None:
        """[0006-CA-02] Each row, and each name of a cell that has several, is a target of its own."""
        rows = JSON_ROW + ("| As texturas e o índice | como desde a fatia 4 "
                           "| `nexum_assets_texture`, `nexum_assets_cache_index` |\n")
        self.fuzzed_slice("concluida", OUTSIDE_DATA.format(rows=rows))
        self.write("Engine/Core/Tests/CMakeLists.txt", "nexum_add_fuzz_target(nexum_core_json SOURCES A.cpp)\n")
        assets = self.write("Engine/Assets/Tests/CMakeLists.txt",
                            "nexum_add_fuzz_target(nexum_assets_cache_index SOURCES A.cpp)\n")
        self.assert_fuzz_targets_missing((16, "nexum_assets_texture"))
        assets.unlink()
        self.assert_fuzz_targets_missing((16, "nexum_assets_texture"), (16, "nexum_assets_cache_index"))
        self.write("Engine/Assets/Tests/CMakeLists.txt",
                   "nexum_add_fuzz_target(nexum_assets_texture SOURCES A.cpp)\n"
                   "nexum_add_fuzz_target(nexum_assets_cache_index SOURCES B.cpp)\n")
        self.assertEqual(self.run_check(), [])

    def test_a_name_built_in_a_loop_stands_for_each_value_of_the_loop(self) -> None:
        """[0006-CA-02] As the readers of the MU module: 'muonline_${target}' is each word a foreach of its file lists."""
        rows = ("| O arquivo de dados | cada campo | `muonline_characters_data` |\n"
                "| Os quadros | cada quadro | `muonline_frame_reader` |\n")
        self.fuzzed_slice("concluida", OUTSIDE_DATA.format(rows=rows))
        for case, loop in {"a list of pairs": READERS_LOOP,
                           "a list of words": "foreach(target IN ITEMS characters_data frame_reader)\n"
                                              "    nexum_add_fuzz_target(muonline_${target} SOURCES A.cpp)\n"
                                              "endforeach()\n"}.items():
            with self.subTest(case=case):
                self.write("Games/MuOnline/Tests/CMakeLists.txt", loop)
                self.assertEqual(self.run_check(), [])

    def test_a_name_built_in_a_loop_stands_only_for_the_values_of_the_loop(self) -> None:
        """[0006-CA-02] Not a word left out of the list, a keyword, a variable, a comment or a list of another file."""
        names = ("muonline_cipher", "muonline_recording", "muonline_fuzzed", "muonline_target", "muonline_ITEMS",
                 "muonline_", "muonline_characters", "kit_grid")
        rows = "".join(f"| O dado {index} | conferido | `{name}` |\n" for index, name in enumerate(names))
        self.fuzzed_slice("concluida", OUTSIDE_DATA.format(rows=rows))
        self.write("Games/MuOnline/Tests/CMakeLists.txt",
                   READERS_LOOP + '# foreach(fuzzed IN ITEMS "Recording;recording")\n')
        self.write("Games/MuOnline/Tools/CMakeLists.txt", "foreach(reader IN ITEMS cipher grid)\nendforeach()\n")
        self.write("Kit/GridRpg/Tests/CMakeLists.txt", "nexum_add_fuzz_target(kit_${target} SOURCES A.cpp)\n")
        self.assert_fuzz_targets_missing(*((15 + index, name) for index, name in enumerate(names)))

    def test_only_a_finished_slice_has_its_fuzz_targets_checked(self) -> None:
        """[0006-CA-02] Before the code, the targets do not exist yet: a draft, an approved plan, one in progress."""
        for status in ("rascunho", "aprovada", "em-andamento"):
            with self.subTest(status=status):
                self.fuzzed_slice(status)
                self.assertEqual(self.run_check(), [])

    def test_only_the_fuzz_column_of_the_outside_data_table_is_read(self) -> None:
        """[0006-CA-02] The code of other columns, tables, sections, code blocks and prose names no target."""
        outside_data = (
            "\n## Dados de fora (INV-12)\n\nO texto cita `not_a_target_in_prose`.\n\n"
            "| Alvo de fuzzing | Dado | Conferência do Nexum |\n|---|---|---|\n"
            "| `nexum_core_json` | O texto | o UTF-8, antes da biblioteca (`not_a_target_in_another_column`) |\n"
            "| nenhum: só um teste lê o índice | O índice | `not_a_target_either` |\n"
            "\n| Item | Nota |\n|---|---|\n| a | `not_a_target_in_another_table` |\n"
            "\n```text\n| x | y | `not_a_target_in_a_code_block` |\n```\n"
            "\n### Uma parte da seção\n\n| Dado | Alvo de fuzzing |\n|---|---|\n| O replay | `nexum_replay` |\n"
            "\n## Testes\n\n| Critério | Alvo de fuzzing |\n|---|---|\n| CA-01 | `not_a_target_of_another_section` |\n"
        )
        self.fuzzed_slice("concluida", outside_data)
        self.assert_fuzz_targets_missing((17, "nexum_core_json"), (32, "nexum_replay"))

    def test_a_proposal_needs_a_status(self) -> None:
        self.write("docs/PROPOSALS.md", "## Abertas\n\n### P-0001: Idea\n- Origem: owner\n")
        self.assert_refused(self.run_check(), "needs a '- Status:'")

    def test_a_proposal_number_cannot_repeat(self) -> None:
        entry = "### P-0001: Idea\n- Status: aberta\n\n"
        self.write("docs/PROPOSALS.md", entry + entry)
        self.assert_refused(self.run_check(), "used more than once")


SEVENTH_SPEC = (
    "---\nid: {number}\ntitulo: Seventh\nstatus: {status}\n---\n\n- CA-01: One thing works.\n- CA-02: Another works.\n"
    + VISUAL_PROOF
)
TESTS_TABLE = (
    "\n## Testes\n\n| Critério | Como é provado | Onde o efeito é observado |\n|---|---|---|\n{rows}"
    "\n## Diagramas\n\nNenhum.\n"
)
TWO_MANUAL_PROOFS = "| CA-01 | verificação manual |\n| CA-02 | verificação manual |\n"
CORE_TESTS = (
    "nexum_add_tests(nexum_core_tests\n    SOURCES\n        JsonTest.cpp\n        VersionTest.cpp\n    DEPS Nexum::Core)\n"
)
JSON_FUZZ = "nexum_add_fuzz_target(nexum_core_json\n    SOURCES JsonFuzzTest.cpp\n    SEEDS x\n    DEPS Nexum::Core)\n"
CPP_TEST = 'TEST_CASE("[{tag}] it works") {{}}\n'
PYTHON_TEST = 'def test_it_works():\n    """[{tag}] It works."""\n'
NOT_CITED = (
    "[docs] specs/{number}-seventh/plan.md: {criterion}: the test '{test}' carries the tag [{number}-{criterion}], but "
    "the row of {criterion} in the table 'Testes' does not cite its program '{program}' in the column 'Como é "
    "provado': cite the program there, between backticks, or take the tag out of the test and write in a comment "
    "which criterion it helps (P-0050)"
)
NOT_FOUND = (
    "[docs] specs/0007-seventh/plan.md: CA-01: the test '{test}' carries the tag [0007-CA-01], but its program cannot "
    "be found: {reason}"
)
NO_PROGRAM_CITES = (
    "no nexum_add_tests(, nexum_add_fuzz_target( or target_sources( of the CMakeLists.txt of its folder cites '{name}' "
    "for a program whose name is written: declare the program and the file with their names written, without variables"
)
TAG_BEFORE = "put the tag right before the command that declares the test, with its name written"


class TaggedProgramsTests(TempRepositoryTest):
    """The tag of a criterion goes only in the tests of the programs that the plan cites for it (P-0050)."""

    def setUp(self) -> None:
        super().setUp()
        self.write("docs/STATUS.md", STATUS)

    def tagged_slice(self, rows: str, status: str = "concluida", number: str = "0007", table: str = TESTS_TABLE) -> None:
        """A slice whose spec has two criteria, proven by hand in its report, and whose plan has the table 'Testes'."""
        folder = f"specs/{number}-seventh"
        self.write(f"{folder}/spec.md", SEVENTH_SPEC.format(number=number, status=status))
        self.write(f"{folder}/plan.md", PLAN + table.format(rows=rows))
        self.write(f"{folder}/tasks.md", "# Tasks\n")
        self.write(f"{folder}/report.md", TWO_MANUAL_PROOFS + VISUAL_PROOF + CLEAN_ROOM + LOCKS_AND_TESTS)

    def assert_findings(self, files: dict[str, str], *expected: str) -> None:
        """With these test files, the check finds exactly the expected texts. The files go away after it."""
        written = [self.write(path, content) for path, content in files.items()]
        try:
            self.assertEqual(self.messages(docs_check.run(self.root)), "\n".join(expected))
        finally:
            for file in written:
                file.unlink()

    def test_a_tag_in_a_program_that_the_row_of_its_criterion_cites_is_accepted(self) -> None:
        """[0007-CA-01] Every way a test has a program, cited between backticks in the column 'Como é provado'."""
        json_test = {"Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag="0007-CA-01")}
        json_fuzz = {"Engine/Core/Tests/CMakeLists.txt": JSON_FUZZ,
                     "Engine/Core/Tests/JsonFuzzTest.cpp": "// [0007-CA-01] The seeds of the reader.\n"}
        python_test = {"scripts/checks/tests/test_a.py": PYTHON_TEST.format(tag="0007-CA-01")}
        cases = {
            "nexum_add_tests(": (
                "| CA-01 | `nexum_core_tests` (as leituras e as recusas) | o valor lido |\n",
                {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS, **json_test}),
            "nexum_add_fuzz_target(, by the name of the target": (
                "| CA-01 | as sementes do `nexum_core_json` | o resultado |\n", json_fuzz),
            "nexum_add_fuzz_target(, by its program of seeds": (
                "| CA-01 | `nexum_core_json_seeds` | o resultado |\n", json_fuzz),
            "target_sources(": (
                "| CA-01 | `nexum_core_tests` | a janela |\n",
                {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS + "if(NEXUM_AUTHORING)\n    target_sources(nexum_core_tests"
                                                                  " PRIVATE\n        OtherTest.cpp ToolTest.cpp)\nendif()\n",
                 "Engine/Core/Tests/ToolTest.cpp": CPP_TEST.format(tag="0007-CA-01")}),
            "a Python test, by its path": (
                "| CA-01 | `scripts/checks/tests/test_a.py`, com a sabotagem | a saída da checagem |\n", python_test),
            "a CMake script, by the first argument of the command after the tag": (
                "| CA-01 | `muclient_draws_frames` | o log |\n",
                {"tests/support/CheckA.cmake":
                     '# [0007-CA-01]\nmuclient_add_run_test(muclient_draws_frames "--frames;300" 0 "drew")\n'}),
            "a CMake script, by the name after NAME in an add_test(": (
                "| CA-01 | `nexum_output_stays` | a pasta |\n",
                {"tests/support/CheckA.cmake": "# [0007-CA-01]\n\nadd_test(NAME nexum_output_stays\n    COMMAND x)\n"}),
            "a row for two criteria": (
                "| CA-01, CA-02 | `nexum_core_tests` | o valor |\n",
                {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS, **json_test,
                 "Engine/Core/Tests/VersionTest.cpp": CPP_TEST.format(tag="0007-CA-02")}),
            "two rows and three programs of a criterion": (
                "| CA-01 | `nexum_core_tests` e `scripts/checks/tests/test_a.py` | o valor |\n"
                "| CA-01 | as sementes do `nexum_core_json` | o resultado |\n",
                {**json_fuzz, "Engine/Core/Tests/CMakeLists.txt": CORE_TESTS + JSON_FUZZ, **json_test, **python_test}),
        }
        for case, (rows, files) in cases.items():
            with self.subTest(case=case):
                self.tagged_slice(rows)
                self.assert_findings(files)

    def test_a_tag_in_a_program_that_the_row_of_its_criterion_does_not_cite_is_refused(self) -> None:
        """[0007-CA-01] The refusal says the plan, the criterion, the file of the test and its program."""
        core = {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS,
                "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag="0007-CA-01")}
        core_refused = NOT_CITED.format(number="0007", criterion="CA-01", test="Engine/Core/Tests/JsonTest.cpp",
                                        program="nexum_core_tests")
        cases = {
            "another program": ("| CA-01 | `nexum_assets_tests` | o valor |\n", core, core_refused),
            "the row of another criterion": ("| CA-02 | `nexum_core_tests` | o valor |\n", core, core_refused),
            "no row for the criterion": ("", core, core_refused),
            "another column": ("| CA-01 | verificação manual | `nexum_core_tests` |\n", core, core_refused),
            "the name without backticks": ("| CA-01 | nexum_core_tests | o valor |\n", core, core_refused),
            "names that only start the same": (
                "| CA-01 | `nexum_core` e `nexum_core_tests_v2` | o valor |\n", core, core_refused),
            "the fuzzer of a fuzz target": (
                "| CA-01 | `nexum_core_json_fuzz` | o resultado |\n",
                {"Engine/Core/Tests/CMakeLists.txt": JSON_FUZZ, "Engine/Core/Tests/JsonFuzzTest.cpp": "// [0007-CA-01]\n"},
                NOT_CITED.format(number="0007", criterion="CA-01", test="Engine/Core/Tests/JsonFuzzTest.cpp",
                                 program="nexum_core_json")),
            "the other program of the same file": (
                "| CA-01 | `nexum_core_tests` | o valor |\n",
                {**core, "Engine/Core/Tests/CMakeLists.txt":
                     CORE_TESTS + "target_sources(nexum_core_extra_tests PRIVATE JsonTest.cpp)\n"},
                NOT_CITED.format(number="0007", criterion="CA-01", test="Engine/Core/Tests/JsonTest.cpp",
                                 program="nexum_core_extra_tests")),
            "a Python test by the name of its file alone": (
                "| CA-01 | `test_a.py` | a saída |\n",
                {"scripts/checks/tests/test_a.py": PYTHON_TEST.format(tag="0007-CA-01")},
                NOT_CITED.format(number="0007", criterion="CA-01", test="scripts/checks/tests/test_a.py",
                                 program="scripts/checks/tests/test_a.py")),
            "a CMake script and another test": (
                "| CA-01 | `nexum_output` | a pasta |\n",
                {"tests/support/CheckA.cmake": "# [0007-CA-01]\nadd_test(NAME nexum_output_stays COMMAND x)\n"},
                NOT_CITED.format(number="0007", criterion="CA-01", test="tests/support/CheckA.cmake:1",
                                 program="nexum_output_stays")),
        }
        for case, (rows, files, refusal) in cases.items():
            with self.subTest(case=case):
                self.tagged_slice(rows)
                self.assert_findings(files, refusal)

    def test_only_the_table_of_the_section_testes_cites_a_program(self) -> None:
        """[0007-CA-01] The same table in another section or in a code block cites nothing; one in a subsection does."""
        table = (
            "\n## Alvos e módulos afetados\n\n| Critério | Como é provado |\n|---|---|\n| CA-01 | `nexum_core_tests` |\n"
            "\n## Testes\n\n```text\n| Critério | Como é provado |\n|---|---|\n| CA-01 | `nexum_core_tests` |\n```\n"
            "\n### Os testes da engine\n\n| Critério | Como é provado | Onde |\n|---|---|---|\n"
            "| CA-02 | `nexum_core_tests` | o valor |\n"
        )
        self.tagged_slice("", table=table)
        self.assert_findings(
            {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS,
             "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag="0007-CA-01"),
             "Engine/Core/Tests/VersionTest.cpp": CPP_TEST.format(tag="0007-CA-02")},
            NOT_CITED.format(number="0007", criterion="CA-01", test="Engine/Core/Tests/JsonTest.cpp",
                             program="nexum_core_tests"),
        )

    def test_only_the_tags_of_the_slice_are_checked_once_for_each_test(self) -> None:
        """[0007-CA-01] The tags of other slices are not a matter of this plan, and a tag written twice is one refusal."""
        test = "".join(CPP_TEST.format(tag=tag) for tag in ("0007-CA-01", "0007-CA-01", "0006-CA-01", "0008-CA-02"))
        self.tagged_slice("| CA-02 | `nexum_assets_tests` | o valor |\n")
        self.assert_findings(
            {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS, "Engine/Core/Tests/JsonTest.cpp": test},
            NOT_CITED.format(number="0007", criterion="CA-01", test="Engine/Core/Tests/JsonTest.cpp",
                             program="nexum_core_tests"),
        )

    def test_a_tagged_test_whose_program_cannot_be_found_is_refused(self) -> None:
        """[0007-CA-01] With the reason, as for a name built from variables, like the loop of the readers of the MU."""
        json_test = CPP_TEST.format(tag="0007-CA-01")
        no_program = NOT_FOUND.format(test="Engine/Core/Tests/JsonTest.cpp",
                                      reason=NO_PROGRAM_CITES.format(name="JsonTest.cpp"))
        cases = {
            "a folder without a CMakeLists.txt": (
                {"Engine/Core/Tests/CMakeLists.txt": "nexum_add_tests(nexum_core_tests SOURCES Json/JsonTest.cpp)\n",
                 "Engine/Core/Tests/Json/JsonTest.cpp": json_test},
                NOT_FOUND.format(test="Engine/Core/Tests/Json/JsonTest.cpp",
                                 reason=NO_PROGRAM_CITES.format(name="JsonTest.cpp"))),
            "a file named in a loop": (
                {"Games/MuOnline/Tests/CMakeLists.txt": READERS_LOOP,
                 "Games/MuOnline/Tests/FrameReaderFuzzTest.cpp": "// [0007-CA-01]\n"},
                NOT_FOUND.format(test="Games/MuOnline/Tests/FrameReaderFuzzTest.cpp",
                                 reason=NO_PROGRAM_CITES.format(name="FrameReaderFuzzTest.cpp"))),
            "a program named with a variable or a generator expression": (
                {"Engine/Core/Tests/CMakeLists.txt": "nexum_add_tests(${module}_tests SOURCES JsonTest.cpp)\n"
                                                    "target_sources($<TARGET_NAME:nexum_core> PRIVATE JsonTest.cpp)\n",
                 "Engine/Core/Tests/JsonTest.cpp": json_test},
                no_program),
            "another command": (
                {"Engine/Core/Tests/CMakeLists.txt": "nexum_add_program(nexum_core_tool SOURCES JsonTest.cpp)\n"
                                                    "add_executable(nexum_core_tests JsonTest.cpp)\n",
                 "Engine/Core/Tests/JsonTest.cpp": json_test},
                no_program),
            "a comment and a string": (
                {"Engine/Core/Tests/CMakeLists.txt": "# nexum_add_tests(nexum_core_tests SOURCES JsonTest.cpp)\n"
                                                    'message("nexum_add_tests(nexum_core_tests SOURCES JsonTest.cpp)")\n',
                 "Engine/Core/Tests/JsonTest.cpp": json_test},
                no_program),
            "a CMake script with no command after the tag": (
                {"tests/support/CheckA.cmake": "add_test(NAME nexum_output_stays COMMAND x) # [0007-CA-01]\n"},
                NOT_FOUND.format(test="tests/support/CheckA.cmake:1",
                                 reason=f"no command follows the comment with the tag: {TAG_BEFORE}")),
            "a CMake script whose test is named with a variable": (
                {"tests/support/CheckA.cmake": "# [0007-CA-01]\nadd_test(NAME ${name} COMMAND x)\n"},
                NOT_FOUND.format(test="tests/support/CheckA.cmake:1",
                                 reason="the first command after the comment with the tag, add_test(, does not write "
                                        f"the name of a test: {TAG_BEFORE}")),
        }
        for case, (files, refusal) in cases.items():
            with self.subTest(case=case):
                self.tagged_slice("| CA-01 | `nexum_core_tests`, `muonline_frame_reader` e `nexum_output_stays` | x |\n")
                self.assert_findings(files, refusal)

    def test_only_a_finished_slice_from_the_seventh_on_is_checked(self) -> None:
        """[0007-CA-01] Slices 0 to 6 came before the rule, and a slice in progress without a task done has no tests."""
        rows = "| CA-01 | `nexum_assets_tests` | o valor |\n"
        for number, status in (("0007", "rascunho"), ("0007", "aprovada"), ("0007", "em-andamento"),
                               ("0006", "concluida"), ("0001", "concluida")):
            with self.subTest(number=number, status=status):
                self.tagged_slice(rows, status=status, number=number)
                self.assert_findings({"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS,
                                      "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag=f"{number}-CA-01")})
        for number in ("0007", "0008", "0012"):
            with self.subTest(number=number, status="concluida"):
                self.tagged_slice(rows, number=number)
                self.assert_findings(
                    {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS,
                     "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag=f"{number}-CA-01")},
                    NOT_CITED.format(number=number, criterion="CA-01", test="Engine/Core/Tests/JsonTest.cpp",
                                     program="nexum_core_tests"),
                )


TENTH_PROOFS = (
    "| CA-01 | `nexum_core_tests` (as leituras) | o valor |\n"
    "| CA-02 | verificação manual no fechamento, com a saída de `tests/hooks/guard-bash.tests.ps1` | a guarda |\n"
)
NO_PROOF = (
    "[docs] specs/0010-tenth/tasks.md: {criterion} has no proof: every task that cites it is done, but no test carries "
    "the tag [0010-{criterion}]: put the tag in a test that the row of {criterion} in the table 'Testes' of the plan "
    "cites, or start its column 'Como é provado' with 'verificação manual', which leaves the proof for the report "
    "(P-0082)"
)
NOT_CITED_BY_THE_TENTH = NOT_CITED.replace("seventh", "tenth").replace("{number}", "0010")
CORE_BUILD = {"Engine/Core/Tests/CMakeLists.txt": CORE_TESTS}
CORE_PROOF = {**CORE_BUILD, "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag="0010-CA-01")}


class CriteriaDuringTheSliceTests(TempRepositoryTest):
    """The questions of the end of a slice, made to each criterion as soon as its tasks are all done (P-0082)."""

    def setUp(self) -> None:
        super().setUp()
        self.write("docs/STATUS.md", STATUS)

    def slice_in_progress(self, tasks: str, rows: str = TENTH_PROOFS, status: str = "em-andamento") -> None:
        """A slice without a report, whose spec has two criteria, with these tasks and these rows of 'Testes'."""
        self.write("specs/0010-tenth/spec.md", SEVENTH_SPEC.format(number="0010", status=status))
        self.write("specs/0010-tenth/plan.md", PLAN + TESTS_TABLE.format(rows=rows))
        self.write("specs/0010-tenth/tasks.md", f"# Tasks\n\n{tasks}\n## Etapas\n\n- [ ] Revisão (`/revisar`)\n")

    def assert_findings(self, files: dict[str, str], *expected: str) -> None:
        written = [self.write(path, content) for path, content in files.items()]
        try:
            self.assertEqual(self.messages(docs_check.run(self.root)), "\n".join(expected))
        finally:
            for file in written:
                file.unlink()

    def test_a_criterion_whose_tasks_are_done_needs_its_tag(self) -> None:
        """[0010-CA-04] The task that finishes the criterion says it, and not the end of the slice."""
        self.slice_in_progress("- [x] T01: The readings (CA-01). Verificação: the tests.\n- [ ] T02: More (CA-02).\n")
        self.assert_findings(CORE_BUILD, NO_PROOF.format(criterion="CA-01"))
        self.assert_findings({**CORE_BUILD, "Engine/Core/Tests/JsonTest.cpp": CPP_TEST.format(tag="0009-CA-01")},
                             NO_PROOF.format(criterion="CA-01"))
        self.assert_findings(CORE_PROOF)

    def test_a_tag_in_the_wrong_place_is_refused_as_soon_as_the_tasks_are_done(self) -> None:
        """[0010-CA-04] As at the end of the slice, also for a criterion proven by hand."""
        self.slice_in_progress("- [x] T01: The readings (CA-01).\n- [x] T02: The guard (CA-02).\n")
        self.assert_findings(
            {"scripts/checks/tests/test_a.py": PYTHON_TEST.format(tag="0010-CA-01")},
            NOT_CITED_BY_THE_TENTH.format(criterion="CA-01", test="scripts/checks/tests/test_a.py",
                                          program="scripts/checks/tests/test_a.py"))
        self.assert_findings(
            {**CORE_PROOF, "Engine/Core/Tests/VersionTest.cpp": CPP_TEST.format(tag="0010-CA-02")},
            NOT_CITED_BY_THE_TENTH.format(criterion="CA-02", test="Engine/Core/Tests/VersionTest.cpp",
                                          program="nexum_core_tests"))

    def test_a_criterion_waits_for_the_last_task_that_cites_it(self) -> None:
        """[0010-CA-04] A task often only starts a criterion. Neither question is made before the last one is done."""
        misplaced = {"scripts/checks/tests/test_a.py": PYTHON_TEST.format(tag="0010-CA-01")}
        for mark in " ~!":
            for tasks in (f"- [x] T01: One part (CA-01).\n- [{mark}] T02: The other (CA-02, CA-01).\n",
                          f"- [{mark}] T01: One part (CA-01).\n- [x] T02: The other (CA-01).\n"):
                with self.subTest(tasks=tasks):
                    self.slice_in_progress(tasks)
                    self.assert_findings(CORE_BUILD)
                    self.assert_findings(misplaced)
        self.slice_in_progress("- [x] T01: One part (CA-01).\n- [x] T02: The other (CA-02, CA-01).\n")
        self.assert_findings(CORE_BUILD, NO_PROOF.format(criterion="CA-01"))

    def test_only_the_first_line_of_a_task_cites_a_criterion(self) -> None:
        """[0010-CA-04] The result under it, a step of the slice, an example and the tag of a test cite nothing."""
        cases = {
            "no task": "",
            "the result of another task": "- [x] T01: The guard (CA-02).\n  - It prepares the CA-01.\n",
            "a step of the slice": "- [x] Revisão (CA-01)\n",
            "a code block": "```text\n- [x] T01: The readings (CA-01).\n```\n",
            "only the tag, in code": "- [x] T01: The readings. Verificação: `[0010-CA-01]`.\n",
        }
        for case, tasks in cases.items():
            with self.subTest(case=case):
                self.slice_in_progress(tasks)
                self.assert_findings(CORE_BUILD)
        self.slice_in_progress("- [x] T01: The readings (CA-01).\n  - The rest of the CA-01 is for later.\n")
        self.assert_findings(CORE_BUILD, NO_PROOF.format(criterion="CA-01"))

    def test_a_criterion_proven_by_hand_waits_for_the_report(self) -> None:
        """[0010-CA-04] Only when the plan starts with it: beside a program, the program still needs the tag."""
        tasks = "- [x] T01: The readings (CA-01).\n"
        for proof in ("verificação manual", "Verificação manual: os tempos, copiados no report"):
            with self.subTest(proof=proof):
                self.slice_in_progress(tasks, f"| CA-01 | {proof} | a saída |\n")
                self.assert_findings(CORE_BUILD)
        for rows in ("| CA-01 | `nexum_core_tests`, e verificação manual minha dos tempos | os tempos |\n",
                     "| CA-01 | verificação manual | a janela |\n| CA-01 | `nexum_core_tests` | o valor |\n",
                     "| CA-01 | `nexum_core_tests` | verificação manual |\n",
                     "| CA-02 | verificação manual | a janela |\n",
                     ""):
            with self.subTest(rows=rows):
                self.slice_in_progress(tasks, rows)
                self.assert_findings(CORE_BUILD, NO_PROOF.format(criterion="CA-01"))

    def test_only_a_slice_in_progress_has_its_tasks_read(self) -> None:
        """[0010-CA-04] An approved slice has nothing done yet, and the report answers for a finished one."""
        for status in ("rascunho", "aprovada"):
            with self.subTest(status=status):
                self.slice_in_progress("- [x] T01: The readings (CA-01).\n", status=status)
                self.assert_findings(CORE_BUILD)

    def test_a_tag_of_a_cmakelists_stands_for_the_command_after_it(self) -> None:
        """[0010-CA-04] In any folder, because a program is declared where it is, and with more than one tag."""
        scene = "# {}\n# The scene, with the image that was approved.\nvisual_proof_add_scene(visual_proof_{} a.png 1)\n"
        run = 'muclient_add_run_test(muclient_draws_frames "--frames;300" 0 "drew")\n'
        proofs = "| CA-01 | `visual_proof_0010_ground` | a imagem |\n| CA-02 | `muclient_draws_frames` | o log |\n"
        self.slice_in_progress("- [x] T01: The ground (CA-01).\n- [x] T02: The log (CA-02).\n", proofs)
        self.assert_findings({"tests/visual/CMakeLists.txt": scene.format("[0010-CA-01]", "0010_ground"),
                              "Games/MuOnline/App/CMakeLists.txt": f"# [0009-CA-05] [0010-CA-02]\n{run}"})
        self.assert_findings({"tests/visual/CMakeLists.txt": scene.format("[0010-CA-01]", "0010_ground"),
                              "Games/MuOnline/App/CMakeLists.txt": f"# [0010-CA-02]  [0009-CA-05]\n{run}"})
        self.assert_findings({"Games/MuOnline/App/CMakeLists.txt": f"# [0010-CA-02]\n{run}"},
                             NO_PROOF.format(criterion="CA-01"))

    def test_a_tag_of_a_cmakelists_in_the_wrong_place_is_refused(self) -> None:
        """[0010-CA-04] During the slice and at its end, with the line, because one file declares many tests."""
        run = 'muclient_add_run_test(muclient_draws_frames "--frames;300" 0 "drew")\n'
        rows = "| CA-01 | `muclient_draws_frames` | o log |\n"
        place = "Games/MuOnline/App/CMakeLists.txt:{}"
        cases = {
            "before another test": (
                "add_test(NAME a COMMAND a)\n\n# [0010-CA-01]\nadd_test(NAME muclient_other COMMAND x)\n" + run,
                NOT_CITED_BY_THE_TENTH.format(criterion="CA-01", test=place.format(3), program="muclient_other")),
            "before a variable of the test": (
                '# [0010-CA-01]\nset(frames_patterns "drew")\n' + run,
                NOT_CITED_BY_THE_TENTH.format(criterion="CA-01", test=place.format(1), program="frames_patterns")),
            "after the test, at the end of the file": (
                run + "# [0010-CA-01]\n",
                NOT_FOUND.replace("0007-seventh", "0010-tenth").replace("0007", "0010").format(
                    test=place.format(2), reason=f"no command follows the comment with the tag: {TAG_BEFORE}")),
        }
        for case, (build, refusal) in cases.items():
            for status in ("em-andamento", "concluida"):
                with self.subTest(case=case, status=status):
                    self.slice_in_progress("- [x] T01: The log (CA-01).\n", rows, status)
                    self.write("specs/0010-tenth/report.md",
                               TWO_MANUAL_PROOFS + VISUAL_PROOF + CLEAN_ROOM + LOCKS_AND_TESTS)
                    self.assert_findings({"Games/MuOnline/App/CMakeLists.txt": build}, refusal)

    def test_a_tag_among_the_words_of_a_cmake_comment_is_refused(self) -> None:
        """[0010-CA-04] It would count for no test in silence. The text of a string is not a comment."""
        refusal = (
            "[docs] {path}: line {line}: the tag [0009-CA-13] shares its comment with other words, so it counts for no "
            "test: leave only tags in the comment right before the command that declares the test, and write the words "
            "in another one"
        )
        self.slice_in_progress("- [ ] T01: The log (CA-01, CA-02).\n")
        for path in ("Games/MuOnline/App/CMakeLists.txt", "tests/support/CheckA.cmake"):
            for comment in ("# [0009-CA-13] The same messages.", "# [0009-CA-13]: a recording.",
                            "# [0009-CA-13], [0009-CA-13]", "# It helps the [0009-CA-13]."):
                with self.subTest(path=path, comment=comment):
                    self.assert_findings({path: f"set(a b)\n{comment}\nadd_test(NAME a COMMAND a)\n"},
                                         refusal.format(path=path, line=2))
            with self.subTest(path=path, comment="none"):
                self.assert_findings({path: 'message("# [0009-CA-13] In a string.")\n'})
        self.assert_findings({"Games/MuOnline/App/CheckA.cmake": "# [0009-CA-13] Not a test.\n"})


TWO_STEPS = "1. **Compile o programa:**\n\n   ```powershell\n   1. not a step\n   ```\n\n2. Abra o mapa.\n"
REHEARSAL_HEADER = "| Passo | Rodado antes? | O que foi visto, ou por que não foi rodado |\n|---|---|---|\n"
TWO_ROWS = "| 1 | sim | o fim diz `OK  build` |\n| 2 | não | a janela pede a sua mão |\n"
NO_ROW = (
    "[docs] specs/{number}-seventh/report.md: line {line}: the step {step} of '## O que você deve testar' has no row of "
    "its own, with every cell filled in, in the table of '### O ensaio do seu teste': add a row with only '{step}' in "
    "the column 'Passo', which says whether the step was run before and what was seen, or why it was not run. The "
    "columns are the ones of templates/report.md (P-0083)"
)


class RehearsalTests(TempRepositoryTest):
    """Each numbered step of the test of the owner has a row in the table of what was run before it (P-0083)."""

    def setUp(self) -> None:
        super().setUp()
        self.write("docs/STATUS.md", STATUS)

    def assert_steps_without_a_row(self, steps: str, rehearsal: str, *expected: tuple[int, int], number: str = "0010",
                                   status: str = "concluida") -> None:
        """The findings are exactly these steps, each with its line. The first line of the steps is the line 5."""
        folder = f"specs/{number}-seventh"
        self.write(f"{folder}/spec.md", SEVENTH_SPEC.format(number=number, status=status))
        self.write(f"{folder}/plan.md", PLAN)
        self.write(f"{folder}/tasks.md", "# Tasks\n")
        self.write(f"{folder}/report.md", f"# Report\n\n## O que você deve testar\n\n{steps}\n{rehearsal}"
                                          f"\n## Critérios\n\n{TWO_MANUAL_PROOFS}\n1. A list of another section.\n"
                                          f"{VISUAL_PROOF}{CLEAN_ROOM}{LOCKS_AND_TESTS}")
        found = self.messages(docs_check.run(self.root))
        shutil.rmtree(self.root / folder)
        self.assertEqual(found, "\n".join(NO_ROW.format(number=number, line=line, step=step) for line, step in expected))

    @staticmethod
    def rehearsal(rows: str, heading: str = "### O ensaio do seu teste", header: str = REHEARSAL_HEADER) -> str:
        return f"{heading}\n\nRodei hoje.\n\n{header}{rows}"

    def test_a_step_with_a_row_of_its_own_is_accepted(self) -> None:
        """[0010-CA-04] The number alone, however it is written, in any order and beside the optional cases."""
        for rows in (TWO_ROWS,
                     "| 2 | não | a janela |\n| 1, o caso opcional | sim | o log |\n| **1.** | sim | o fim |\n"):
            with self.subTest(rows=rows):
                self.assert_steps_without_a_row(TWO_STEPS, self.rehearsal(rows))
        more = "| Tempo | O que foi visto, ou por que não foi rodado | Rodado antes? | Passo |\n|---|---|---|---|\n"
        self.assert_steps_without_a_row(
            TWO_STEPS, self.rehearsal("| 9 s | o fim | sim | 1 |\n| 2 s | o mapa | sim | 2 |\n", header=more))

    def test_a_step_without_a_row_of_its_own_is_refused(self) -> None:
        """[0010-CA-04] The refusal says the line and the number. A row for something else is not the row of a step."""
        cases = {
            "no rehearsal at all": ("", (5, 1), (11, 2)),
            "a row for only one of them": (self.rehearsal("| 1 | sim | o fim |\n"), (11, 2)),
            "the row of an optional case": (
                self.rehearsal("| 1 | sim | o fim |\n| 2, o caso opcional | sim | o mapa |\n"), (11, 2)),
            "a row for the two": (self.rehearsal("| 1 e 2 | sim | tudo |\n| 1 a 2 | sim | tudo |\n"), (5, 1), (11, 2)),
            "a longer number": (self.rehearsal("| 1 | sim | o fim |\n| 12 | sim | o mapa |\n"), (11, 2)),
            "a row in a code block": (self.rehearsal(f"\n```text\n{REHEARSAL_HEADER}{TWO_ROWS}```\n", header=""),
                                      (5, 1), (11, 2)),
            "the table under another heading": (self.rehearsal(TWO_ROWS, "### Os tempos"), (5, 1), (11, 2)),
            "the table under a heading after it": (
                f"### O ensaio do seu teste\n\nRodei hoje.\n\n### Os tempos\n\n{REHEARSAL_HEADER}{TWO_ROWS}",
                (5, 1), (11, 2)),
        }
        for case, (rehearsal, *expected) in cases.items():
            with self.subTest(case=case):
                self.assert_steps_without_a_row(TWO_STEPS, rehearsal, *expected)

    def test_a_row_that_says_nothing_is_not_the_row_of_a_step(self) -> None:
        """[0010-CA-04] An empty cell, the dots of the template or a table without one of its three columns."""
        first = "| 1 | sim | o fim |\n"
        for row in ("| 2 | | |\n", "| 2 | sim | |\n", "| 2 | | o mapa |\n", "| 2 | sim | ... |\n", "| 2 | — | o mapa |\n",
                    "| 2 | sim |\n", "| 2 |\n"):
            with self.subTest(row=row):
                self.assert_steps_without_a_row(TWO_STEPS, self.rehearsal(first + row), (11, 2))
        for header in ("| Passo | Rodado antes? | Tempo |\n|---|---|---|\n",
                       "| Passo | Quando | O que foi visto, ou por que não foi rodado |\n|---|---|---|\n",
                       "| Critério | Rodado antes? | O que foi visto, ou por que não foi rodado |\n|---|---|---|\n"):
            with self.subTest(header=header):
                self.assert_steps_without_a_row(TWO_STEPS, self.rehearsal(TWO_ROWS, header=header), (5, 1), (11, 2))

    def test_two_steps_with_the_same_number_need_two_rows(self) -> None:
        """[0010-CA-04] As in two lists, or in a list that has '1.' in every item: one row tells of one step."""
        steps = "1. Compile.\n\n### Com o servidor\n\n1. Ligue o servidor.\n"
        self.assert_steps_without_a_row(steps, self.rehearsal("| 1 | sim | o fim |\n"), (9, 1))
        self.assert_steps_without_a_row(steps, self.rehearsal("| 1 | sim | o fim |\n| 1 | sim | o servidor |\n"))

    def test_only_the_numbered_items_of_the_first_level_are_steps(self) -> None:
        """[0010-CA-04] Not a list inside a step, a text with a number, a code block or the list of the rehearsal."""
        steps = ("1) Compile.\n   1. a list inside it\n   2. with two items\n\n  2. Abra o mapa.\n- 3. um traço\n"
                 "10 minutos bastam.\n4.5 segundos, no máximo.\n**5.** Em negrito.\n```text\n6. a saída\n```\n")
        self.assert_steps_without_a_row(steps, "", (5, 1), (9, 2))
        self.assert_steps_without_a_row(steps, self.rehearsal(f"{TWO_ROWS}\n1. o que vi\n2. e depois\n3. e no fim\n"))
        self.assert_steps_without_a_row("Nada para testar.\n", "")
        self.assert_steps_without_a_row("10. O décimo passo.\n", self.rehearsal(TWO_ROWS), (5, 10))

    def test_only_a_finished_slice_from_the_tenth_on_needs_the_rehearsal(self) -> None:
        """[0010-CA-04] The template has the table since the end of slice 9, and a slice in progress has no report."""
        for number, status in (("0009", "concluida"), ("0001", "concluida"), ("0010", "em-andamento"),
                               ("0010", "aprovada"), ("0010", "rascunho")):
            with self.subTest(number=number, status=status):
                self.assert_steps_without_a_row(TWO_STEPS, "", number=number, status=status)
        for number in ("0010", "0011", "0100"):
            with self.subTest(number=number, status="concluida"):
                self.assert_steps_without_a_row(TWO_STEPS, "", (5, 1), (11, 2), number=number)


class StatusSizeTests(TempRepositoryTest):
    """Every session starts by reading the 'Agora' of the STATUS, so it stays short (P-0085)."""

    def assert_size(self, now: str, refused: int | None = None, after: str = "\n## Próxima ação\n\nSeguir.\n") -> None:
        self.write("docs/STATUS.md", f"{STATUS}\n## Agora\n{now}{after}")
        expected = "" if refused is None else (
            f"[docs] docs/STATUS.md: '## Agora' has {refused} characters, and the most is 3000, because every session "
            "starts by reading it: leave only the slice in progress or the last one, the next one and the warnings that "
            "still hold. What a slice delivered goes to 'Concluídas', in docs/ROADMAP.md, and to its report (P-0085)")
        self.assertEqual(self.messages(docs_check.run(self.root)), expected)

    def test_a_now_that_is_too_long_is_refused(self) -> None:
        """[0010-CA-04] The refusal says the size and the limit. A letter with an accent is one character."""
        self.assert_size("\n" + "ã" * 3000 + "\n")
        self.assert_size("\n" + "ã" * 3001 + "\n", refused=3001)
        self.assert_size("\n" + "a" * 14797 + "\n", refused=14797, after="")

    def test_the_whole_section_counts_and_nothing_else(self) -> None:
        """[0010-CA-04] Its subsections, links and code count; the blank lines around it and the other sections do not."""
        parts = "a" * 1490 + "\n\n### Os arquivos reais\n\n" + "b" * 1485
        self.assertEqual(len(parts), 3000)
        self.assert_size(f"\n{parts}\n")
        self.assert_size(f"\n{parts}b\n", refused=3001)
        self.assert_size(f"\n\n\n{parts}\n\n\n\n")
        code = "```text\n## Not a section\n" + "c" * 2971 + "\n```"
        self.assertEqual(len(code), 3000)
        self.assert_size(f"\n{code}\n")
        self.assert_size(f"\n{code}d\n", refused=3001)
        for title in ("Próxima ação", "Histórico"):
            with self.subTest(title=title):
                self.assert_size("\nCurto.\n", after=f"\n## {title}\n\n{'d' * 9000}\n")


GONE = (
    "[docs] {path}: line {line}: {item} is not in the table of docs/TECH_DEBT.md, which an item leaves when it is "
    "solved: say how it is now, without the item, or cite the proposal, the ADR or the report that tells how it was "
    "solved (P-0085)"
)
DEBT_TABLE = "# Items\n\n| ID | Item | Destino |\n|---|---|---|\n| TD-0001 | A thing | M7 |\n"


class GoneDebtsTests(TempRepositoryTest):
    """What tells how things are now cites only the provisional items that are still in the table (P-0085)."""

    def setUp(self) -> None:
        super().setUp()
        self.write("docs/STATUS.md", STATUS)
        self.write("docs/TECH_DEBT.md", DEBT_TABLE)

    def assert_findings(self, path: str, content: str, *expected: str) -> None:
        """With this file, the check finds exactly the expected texts. The file goes back to what it was after it."""
        file = self.root / path
        before = file.read_text(encoding="utf-8") if file.exists() else None
        self.write(path, content)
        self.assertEqual(self.messages(docs_check.run(self.root)), "\n".join(expected))
        if before is None:
            file.unlink()
        else:
            self.write(path, before)

    def test_an_item_that_is_gone_is_refused_in_a_living_document_and_in_the_code(self) -> None:
        """[0010-CA-04] In every kind of file, with the line. The same citation of an item of the table is accepted."""
        for path in ("CLAUDE.md", "docs/ROADMAP.md", "docs/modules/a.md", "docs/adr/README.md",
                     "docs/referencia/README.md", "templates/report.md", ".claude/skills/a/SKILL.md",
                     "Engine/Core/Public/Nexum/Core/A.hpp", "Engine/Core/Tests/ATest.cpp", "Engine/Render/A.hlsl",
                     "Games/MuOnline/CMakeLists.txt", "tests/integration/openmu/A.cmake", "scripts/a.py",
                     ".claude/hooks/a.ps1", ".github/workflows/ci.yml", ".githooks/pre-push", ".clang-tidy", "vcpkg.json"):
            with self.subTest(path=path):
                self.assert_findings(path, "One line.\nAs the TD-0001 says.\n")
                self.assert_findings(path, "One line.\nAs the TD-0002 says.\n",
                                     GONE.format(path=path, line=2, item="TD-0002"))

    def test_each_item_that_is_gone_is_told_once_for_each_line(self) -> None:
        """[0010-CA-04] Also in a link, in code and in a code block, and never the ones of the table beside it."""
        self.assert_findings(
            "docs/A.md",
            "TD-0002, TD-0001 and the TD-0002 again.\n\n`TD-0002` ([x](TECH_DEBT.md))\n\n```text\nTD-0002/TD-0001\n```\n",
            *(GONE.format(path="docs/A.md", line=line, item="TD-0002") for line in (1, 3, 6)))
        self.assert_findings("docs/A.md", "The shape is TD-NNNN, and not TD-00022 or XTD-0002.\n")

    def test_what_tells_how_things_were_may_cite_an_item_that_is_gone(self) -> None:
        """[0010-CA-04] The specs, the ADRs, the proposals, the copies of the center and the history of the STATUS."""
        folder = "specs/0001-first"
        self.write(f"{folder}/spec.md", "---\nid: 0001\ntitulo: First\nstatus: rascunho\n---\n")
        self.write(f"{folder}/plan.md", PLAN)
        for name in ("spec.md", "plan.md", "tasks.md", "report.md"):
            with self.subTest(name=name):
                text = "---\nid: 0001\ntitulo: First\nstatus: rascunho\n---\n" if name == "spec.md" else PLAN
                self.assert_findings(f"{folder}/{name}", f"{text}\nThe TD-0002 is solved.\n")
        self.write("docs/adr/README.md", "[0001](0001-decision.md)\n")
        self.assert_findings("docs/adr/0001-decision.md", ADR.format(id="0001", status="aceita", by="") + "TD-0002\n")
        (self.root / "docs/adr/README.md").unlink()
        self.assert_findings("docs/PROPOSALS.md", "### P-0001: Idea\n- Status: aceita, com o TD-0002\n")
        self.assert_findings("docs/referencia/spec.md", "The TD-0002 of the center.\n")
        self.assert_findings(
            "docs/STATUS.md",
            f"{STATUS}\n## Agora\n\nTD-0002\n\n## Histórico\n\nTD-0002\n\n### 2026\n\nTD-0002\n\n## Notas\n\nTD-0002\n",
            *(GONE.format(path="docs/STATUS.md", line=line, item="TD-0002") for line in (10, 22)))
        self.assert_findings("docs/A.md", "## Histórico\n\nTD-0002\n",
                             GONE.format(path="docs/A.md", line=3, item="TD-0002"))

    def test_only_a_row_of_the_table_keeps_an_item(self) -> None:
        """[0010-CA-04] An item cited inside the row of another one, or in the text around the table, is gone."""
        self.assert_findings("docs/TECH_DEBT.md", DEBT_TABLE.replace("A thing", "What was left of the TD-0002"),
                             GONE.format(path="docs/TECH_DEBT.md", line=5, item="TD-0002"))
        self.assert_findings("docs/TECH_DEBT.md", f"{DEBT_TABLE}\nThe TD-0002 is solved.\n",
                             GONE.format(path="docs/TECH_DEBT.md", line=7, item="TD-0002"))
        self.assert_findings("docs/TECH_DEBT.md", f"{DEBT_TABLE}| TD-0002 | Another | M7 |\n\nThe TD-0002 waits.\n")
        (self.root / "docs/TECH_DEBT.md").unlink()
        self.assert_findings("docs/A.md", "TD-0001\n", GONE.format(path="docs/A.md", line=1, item="TD-0001"))

    def test_an_item_that_is_gone_on_purpose_is_accepted_only_where_the_list_says(self) -> None:
        """[0010-CA-04] In that file and in the one of the list. Any other item there, and that item elsewhere, are not."""
        self.write("docs/TECH_DEBT.md", "# Items\n")
        for place, item in sorted(docs_check.GONE_ON_PURPOSE):
            with self.subTest(place=place, item=item):
                for accepted in (place, "scripts/checks/nexum_checks/docs_check.py"):
                    self.assert_findings(accepted, f"# The {item}.\n")
                self.assert_findings(place, "# The TD-0002, or the TD-0001.\n", *(
                    GONE.format(path=place, line=1, item=other) for other in ("TD-0001", "TD-0002")
                    if (place, other) not in docs_check.GONE_ON_PURPOSE))
                for refused in ("docs/A.md", "scripts/checks/nexum_checks/other_check.py"):
                    self.assert_findings(refused, f"# The {item}.\n", GONE.format(path=refused, line=1, item=item))

    def test_the_list_of_the_items_gone_on_purpose_has_no_old_line(self) -> None:
        """[0010-CA-04] In the files of the project, each one is still cited there and is still out of the table."""
        project = CHECKS_FOLDER.parent.parent
        table = (project / "docs/TECH_DEBT.md").read_text(encoding="utf-8")
        for place, item in sorted(docs_check.GONE_ON_PURPOSE):
            with self.subTest(place=place, item=item):
                self.assertIn(item, (project / place).read_text(encoding="utf-8"))
                self.assertNotIn(f"\n| {item} |", table)


if __name__ == "__main__":
    unittest.main()
