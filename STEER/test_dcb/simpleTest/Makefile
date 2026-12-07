CXXFLAGS   := -g $(FLAGS_OPENMP) -O3

CPP_FILES   := $(wildcard *.cpp)
EXE_FILES   := $(patsubst %.cpp, %.exe, $(CPP_FILES))

.PHONY: all clean help
all: $(EXE_FILES)

%.exe: %.cpp
	$(MPICXX) $(CXXFLAGS) $< -o $@

%: %.exe
	@

clean:
	@$(RM) $(EXE_FILES)