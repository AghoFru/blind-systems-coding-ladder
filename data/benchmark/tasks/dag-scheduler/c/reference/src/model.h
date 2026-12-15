#pragma once

#include "text.h"

#define MAX_WORKERS 64
#define MAX_JOBS 5000
#define MAX_RESOURCES 64
#define MAX_DURATION 1000000
#define MAX_COUNT 1000000

typedef struct {
	char *name;
	int count, line;
} ResourceDecl;

typedef struct {
	char *name;
	int count;
} ResourceReq;

typedef struct {
	char *name;
	int dur, prio;
	StrVec after;
	ResourceReq *res;
	int nres, line;
} JobDecl;

typedef struct {
	int workers;
	ResourceDecl *resources;
	int nresources;
	JobDecl *jobs;
	int njobs;
} Problem;

void job_decl_free(JobDecl *j);
void problem_add_resource(Problem *p, char *name, int count, int line);
void problem_add_job(Problem *p, const JobDecl *j);
void problem_free(Problem *p);

