##############################################
# NexBank Employee Portal — Makefile
##############################################

CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
TARGET   = nexbank_emp
SRCS     = main.cpp employee.cpp customer.cpp \
           attendance.cpp payroll.cpp \
           approval.cpp audit_logger.cpp emp_server.cpp database.cpp
OBJS     = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^
	@echo ""
	@echo "  Build successful! Run: ./nexbank_emp"
	@echo ""

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
