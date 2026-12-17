import unittest

from support import TempRepositoryTest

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
        for destination in ("fatia 3", "fatia de escala", "M1", "M12"):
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

    def test_a_destination_in_a_slice_still_to_come_is_accepted(self) -> None:
        """[0006-CA-01] Only a finished spec closes a slice: a draft, an approved one, one in progress, or none yet."""
        for status in ("rascunho", "aprovada", "em-andamento"):
            with self.subTest(status=status):
                self.spec(status, extra=("tasks.md",))
                self.debt("fatia 1")
                self.assertEqual(self.run_check(), [])
        self.finished_slice()
        for destination in ("fatia 2", "fatia de escala", "M1"):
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


if __name__ == "__main__":
    unittest.main()
