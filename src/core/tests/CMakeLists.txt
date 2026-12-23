set(sources
    main.cpp
    TestColoredInkRemover.cpp
    TestNonTextMarkRemover.cpp
    TestContentSpanFinder.cpp
    TestDeskewParams.cpp
    TestEraserBrush.cpp
    TestObliqueFinder.cpp
    TestImageId.cpp
    TestMargins.cpp
    TestPageFinder.cpp
    TestPageId.cpp
    TestPageRange.cpp
    TestPageSequence.cpp
    TestSelectContentApply.cpp
    TestSmartFilenameOrdering.cpp
    TestUnits.cpp)

add_executable(core_tests ${sources})
target_link_libraries(
    core_tests
    PRIVATE core Boost::unit_test_framework ${EXTRA_LIBS})

add_test(NAME core_tests COMMAND core_tests --log_level=message)