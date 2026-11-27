Read CLAUDE.md and docs/DECISIONS.md, then open PLAN.md and find stage $ARGUMENTS.

Read what the stage names before writing code. For anything ported from the JavaScript, read the
original from history (`git show 2e95351^:<path>`) -- it was deleted, and it is the behaviour being
matched. Implement what the stage lists, gate against tests/reference/ as well as the tests the
stage names, and build with

    cmake -S . -B build
    cmake --build build -j
    ctest --test-dir build --output-on-failure

If the stage is built differently than PLAN.md says, edit PLAN.md. Stop at the end of the stage and
report; do not begin the next one.
