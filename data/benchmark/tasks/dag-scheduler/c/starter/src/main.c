#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "critical.h"
#include "graph.h"
#include "model.h"
#include "parser.h"
#include "report.h"
#include "simulator.h"
#include "text.h"

static char *read_all(FILE *in) {
	int cap = 4096;
	int len = 0;
	char *buf = xmalloc((size_t)cap);
	for (;;) {
		size_t got = fread(buf + len, 1, (size_t)(cap - len - 1), in);
		len += (int)got;
		if (got == 0) break;
		if (len + 1 >= cap) {
			cap *= 2;
			buf = xrealloc(buf, (size_t)cap);
		}
	}
	buf[len] = '\0';
	return buf;
}

static void fail(Err *e) {
	printf("error: %s\n", e->msg);
	err_free(e);
}

int main(void) {
	Err err = {NULL};
	Problem problem;
	Graph graph;
	memset(&problem, 0, sizeof problem);
	char *text = read_all(stdin);
	int rc = parse_problem(text, &problem, &err);
	free(text);
	if (rc != 0) {
		fail(&err);
		problem_free(&problem);
		return 0;
	}
	rc = graph_build(&problem, &graph, &err);
	problem_free(&problem);
	if (rc != 0) {
		fail(&err);
		graph_free(&graph);
		return 0;
	}
	Result *result = simulate(&graph);
	CriticalPath critical = compute_critical_path(&graph);
	int *slack = compute_slack(&graph);
	char *report = format_report(&graph, result, &critical, slack);
	fputs(report, stdout);
	free(report);
	free(slack);
	intvec_free(&critical.jobs);
	result_free(result);
	graph_free(&graph);
	return 0;
}
