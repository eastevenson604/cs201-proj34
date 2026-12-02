CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -g
HEADERS = BTree.h Hospital_Types.h CSVLoader.h Person_Generator.h Simulation.h WaitEstimator.h

# Console program (what `make run` runs)
TARGET = hospital
SRC = hospital.cpp

# Optional SFML GUI (built by `make all` only if SFML is installed).
# Supports SFML 2.6 and 3.x. If SFML isn't on the default search path:
#   make all SFML_DIR=C:/SFML-3.0.0
GUI_TARGET = hospital_gui
GUI_SRC = HospitalGUI.cpp
SFML_LIBS = -lsfml-graphics -lsfml-window -lsfml-system
ifdef SFML_DIR
SFML_INC = -I$(SFML_DIR)/include
SFML_LIBDIR = -L$(SFML_DIR)/lib
endif

# Builds the console program, then tries the GUI. If SFML isn't installed the GUI
# is skipped with a short note instead of failing, so `make all` still succeeds.
all: $(TARGET)
	@$(MAKE) --no-print-directory $(GUI_TARGET) 2>/dev/null \
		|| echo "Note: GUI not built (SFML not found). Console program is ready: make run"

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe $(GUI_TARGET) $(GUI_TARGET).exe

# File rules used by the targets above
$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

$(GUI_TARGET): $(GUI_SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SFML_INC) $(GUI_SRC) -o $(GUI_TARGET) $(SFML_LIBDIR) $(SFML_LIBS)

.PHONY: all run clean
