set(TEST_SOURCES
    TestByteStringMoveThreads.cpp
    TestThread.cpp
)

foreach(source IN LISTS TEST_SOURCES)
    serenity_test("${source}" LibThreading LIBS LibThreading)
endforeach()
