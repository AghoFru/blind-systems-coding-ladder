#include "model.h"

#include <stdlib.h>
#include <string.h>

void job_decl_free(JobDecl *j) {
	free(j->name);
	strvec_free(&j->after);
	for (int i = 0; i < j->nres; i++) free(j->res[i].name);
	free(j->res);
	memset(j, 0, sizeof *j);
}

void problem_add_resource(Problem *p, char *name, int count, int line) {
	p->resources = xrealloc(p->resources, (size_t)(p->nresources + 1) * sizeof(ResourceDecl));
	ResourceDecl *r = &p->resources[p->nresources++];
	r->name = name;
	r->count = count;
	r->line = line;
}

void problem_add_job(Problem *p, const JobDecl *j) {
	p->jobs = xrealloc(p->jobs, (size_t)(p->njobs + 1) * sizeof(JobDecl));
	p->jobs[p->njobs++] = *j;
}

void problem_free(Problem *p) {
	for (int i = 0; i < p->nresources; i++) free(p->resources[i].name);
	free(p->resources);
	for (int i = 0; i < p->njobs; i++) job_decl_free(&p->jobs[i]);
	free(p->jobs);
	memset(p, 0, sizeof *p);
}
