CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -g
TARGET = hospital
SRC = hospital.cpp
HEADERS = BTree.h Hospital_Types.h CSVLoader.h Person_Generator.h Simulation.h WaitEstimator.h

# ---- SFML GUI ----
# Supports SFML 2.6 and 3.x. Point SFML_DIR at an install if it isn't on the default search path,
# e.g.  make gui SFML_DIR=C:/SFML-3.0.0
GUI_TARGET = hospital_gui
GUI_SRC = HospitalGUI.cpp
SFML_LIBS = -lsfml-graphics -lsfml-window -lsfml-system
ifdef SFML_DIR
SFML_INC = -I$(SFML_DIR)/include
SFML_LIBDIR = -L$(SFML_DIR)/lib
endif

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

gui: $(GUI_TARGET)

$(GUI_TARGET): $(GUI_SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SFML_INC) $(GUI_SRC) -o $(GUI_TARGET) $(SFML_LIBDIR) $(SFML_LIBS)

run-gui: $(GUI_TARGET)
	./$(GUI_TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe $(GUI_TARGET) $(GUI_TARGET).exe

.PHONY: all run gui run-gui clean
