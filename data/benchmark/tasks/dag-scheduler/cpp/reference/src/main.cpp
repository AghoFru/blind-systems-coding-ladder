#include <iostream>
#include <iterator>
#include <string>

#include "critical.hpp"
#include "graph.hpp"
#include "parser.hpp"
#include "report.hpp"
#include "simulator.hpp"
#include "text.hpp"

static std::string readAll(std::istream& in) {
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static void fail(const std::string& msg) {
    std::cout << "error: " << msg << "\n";
}

int main() {
    std::string text = readAll(std::cin);
    try {
        Problem problem = parse(text);
        Graph graph = buildGraph(problem);
        Result result = simulate(graph);
        CriticalPath critical = computeCriticalPath(graph);
        std::cout << formatReport(graph, result, critical, computeSlack(graph));
    } catch (const InputError& e) {
        fail(e.what());
    }
    return 0;
}
