#include "parser.h"

#include <stdlib.h>
#include <string.h>

static int parse_workers(Problem *p, const StrVec *f, int line, Err *e) {
	int n;
	if (f->len != 2) { line_error(e, line, "workers needs one integer"); return -1; }
	if (!parse_int(f->items[1], &n) || n < 1 || n > MAX_WORKERS) {
		line_error(e, line, "bad worker count '%s'", f->items[1]);
		return -1;
	}
	p->workers = n;
	return 0;
}

static int parse_resource(Problem *p, const StrVec *f, int line, Err *e) {
	int n;
	if (f->len != 3) { line_error(e, line, "resource needs a name and a count"); return -1; }
	if (!valid_name(f->items[1])) {
		line_error(e, line, "bad resource name '%s'", f->items[1]);
		return -1;
	}
	if (!parse_int(f->items[2], &n) || n < 1 || n > MAX_COUNT) {
		line_error(e, line, "bad resource count '%s'", f->items[2]);
		return -1;
	}
	problem_add_resource(p, xstrndup(f->items[1], strlen(f->items[1])), n, line);
	return 0;
}

static void job_add_req(JobDecl *job, char *name, int count) {
	job->res = xrealloc(job->res, (size_t)(job->nres + 1) * sizeof(ResourceReq));
	job->res[job->nres].name = name;
	job->res[job->nres].count = count;
	job->nres++;
}

static int parse_res_list(JobDecl *job, const char *val, int line, Err *e) {
	StrVec items = {0};
	int rc = 0;
	split_list(val, &items);
	for (int i = 0; i < items.len && rc == 0; i++) {
		char *name;
		char *cnt;
		int n;
		int ok = split_pair(items.items[i], ':', &name, &cnt);
		if (!ok || !valid_name(name)) {
			line_error(e, line, "bad resource request '%s'", items.items[i]);
			rc = -1;
		} else if (!parse_int(cnt, &n) || n < 1 || n > MAX_COUNT) {
			line_error(e, line, "bad resource amount '%s'", cnt);
			rc = -1;
		} else {
			job_add_req(job, name, n);
			name = NULL;
		}
		free(name);
		free(cnt);
	}
	strvec_free(&items);
	return rc;
}

static int parse_after_list(JobDecl *job, const char *val, int line, Err *e) {
	StrVec names = {0};
	int rc = 0;
	split_list(val, &names);
	for (int i = 0; i < names.len; i++) {
		if (!valid_name(names.items[i])) {
			line_error(e, line, "bad dependency name '%s'", names.items[i]);
			rc = -1;
			break;
		}
		strvec_push(&job->after, xstrndup(names.items[i], strlen(names.items[i])));
	}
	strvec_free(&names);
	return rc;
}

static int apply_attr(JobDecl *job, const char *key, const char *val, int line, Err *e) {
	int n;
	if (strcmp(key, "dur") == 0) {
		if (!parse_int(val, &n) || n < 1 || n > MAX_DURATION) {
			line_error(e, line, "bad duration '%s'", val);
			return -1;
		}
		job->dur = n;
	} else if (strcmp(key, "prio") == 0) {
		if (!parse_int(val, &n)) { line_error(e, line, "bad priority '%s'", val); return -1; }
		job->prio = n;
	} else if (strcmp(key, "after") == 0) {
		return parse_after_list(job, val, line, e);
	} else if (strcmp(key, "res") == 0) {
		return parse_res_list(job, val, line, e);
	} else {
		line_error(e, line, "unknown attribute '%s'", key);
		return -1;
	}
	return 0;
}

static int attr_seen(int *flags, const char *key) {
	static const char *const known[] = {"dur", "prio", "after", "res"};
	for (int i = 0; i < 4; i++) {
		if (strcmp(key, known[i]) == 0) {
			int was = flags[i];
			flags[i] = 1;
			return was;
		}
	}
	return 0;
}

static int parse_job_attrs(JobDecl *job, const StrVec *f, int line, Err *e, int *flags) {
	for (int i = 2; i < f->len; i++) {
		char *key;
		char *val;
		int ok = split_pair(f->items[i], '=', &key, &val);
		int rc = 0;
		if (!ok) {
			line_error(e, line, "expected key=value, got '%s'", f->items[i]);
			rc = -1;
		} else if (attr_seen(flags, key)) {
			line_error(e, line, "attribute '%s' given twice", key);
			rc = -1;
		} else {
			rc = apply_attr(job, key, val, line, e);
		}
		free(key);
		free(val);
		if (rc != 0) return -1;
	}
	return 0;
}

static int parse_job(Problem *p, const StrVec *f, int line, Err *e) {
	JobDecl job;
	int flags[4] = {0, 0, 0, 0};
	if (f->len < 2) { line_error(e, line, "job needs a name"); return -1; }
	if (!valid_name(f->items[1])) {
		line_error(e, line, "bad job name '%s'", f->items[1]);
		return -1;
	}
	memset(&job, 0, sizeof job);
	job.name = xstrndup(f->items[1], strlen(f->items[1]));
	job.line = line;
	if (parse_job_attrs(&job, f, line, e, flags) != 0) { job_decl_free(&job); return -1; }
	if (!flags[0]) {
		line_error(e, line, "job '%s' has no dur", job.name);
		job_decl_free(&job);
		return -1;
	}
	problem_add_job(p, &job);
	return 0;
}

static int parse_line(Problem *p, const StrVec *f, int line, int *seen_workers, int *seen_run,
		      Err *e) {
	const char *d = f->items[0];
	if (strcmp(d, "workers") == 0) {
		if (*seen_workers) { line_error(e, line, "workers declared twice"); return -1; }
		*seen_workers = 1;
		return parse_workers(p, f, line, e);
	}
	if (strcmp(d, "resource") == 0) return parse_resource(p, f, line, e);
	if (strcmp(d, "job") == 0) return parse_job(p, f, line, e);
	if (strcmp(d, "run") == 0) {
		if (f->len != 1) { line_error(e, line, "run takes no arguments"); return -1; }
		*seen_run = 1;
		return 0;
	}
	line_error(e, line, "unknown directive '%s'", d);
	return -1;
}

int parse_problem(const char *text, Problem *p, Err *e) {
	int seen_workers = 0;
	int seen_run = 0;
	int line_no = 0;
	size_t pos = 0;
	size_t total = strlen(text);
	while (pos <= total && !seen_run) {
		size_t end = pos;
		while (end < total && text[end] != '\n') end++;
		line_no++;
		int len = strip_comment(text + pos, (int)(end - pos));
		StrVec fields = {0};
		split_fields(text + pos, len, &fields);
		pos = end + 1;
		if (fields.len > 0) {
			int rc = parse_line(p, &fields, line_no, &seen_workers, &seen_run, e);
			strvec_free(&fields);
			if (rc != 0) return -1;
		} else {
			strvec_free(&fields);
		}
	}
	if (!seen_workers) { err_set(e, "missing workers"); return -1; }
	if (!seen_run) { err_set(e, "missing run"); return -1; }
	return 0;
}
