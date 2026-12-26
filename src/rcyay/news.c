/*
 *  news.c - Arch-News vor -Syu und bei -Pw
 *
 *  Copyright (c) 2026 rcyay-Entwickler
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "config.h"
#include "conf.h"
#include "rcyay.h"

/* Bau-Datum des neuesten installierten Pakets aus den Arch-Repos, 0 = keines.
 * News, die älter sind, hat das System schon hinter sich. */
static time_t arch_baseline(void)
{
	time_t newest = 0;
	for(alpm_list_t *i = alpm_db_get_pkgcache(alpm_get_localdb(R.handle)); i; i = i->next) {
		alpm_pkg_t *lp = i->data;
		alpm_pkg_t *rp = rc_repo_find(alpm_pkg_get_name(lp));
		const char *db = rp ? alpm_db_get_name(alpm_pkg_get_db(rp)) : NULL;
		if(db && (!strcmp(db, "core") || !strcmp(db, "extra") || !strcmp(db, "multilib")) &&
				(time_t)alpm_pkg_get_builddate(lp) > newest) {
			newest = (time_t)alpm_pkg_get_builddate(lp);
		}
	}
	return newest;
}

/* Inhalt von <tag>…</tag> innerhalb [s, end): Entities aufgelöst, ohne
 * Steuerzeichen (der Text kommt aus dem Netz und geht aufs Terminal). */
static char *xml_field(const char *s, const char *end, const char *tag)
{
	static const struct { const char *e; char c; } ent[] = {
		{ "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' },
		{ "&quot;", '"' }, { "&#39;", '\'' }, { "&apos;", '\'' }, { NULL, 0 }
	};
	char open[32], close[32], *r, *w;
	const char *a, *b;
	snprintf(open, sizeof(open), "<%s>", tag);
	snprintf(close, sizeof(close), "</%s>", tag);
	a = strstr(s, open);
	if(!a || a >= end) {
		return NULL;
	}
	a += strlen(open);
	b = strstr(a, close);
	if(!b || b > end || !(r = w = malloc((size_t)(b - a) + 1))) {
		return NULL;
	}
	while(a < b) {
		unsigned char c = (unsigned char)*a;
		if(c == '&') {
			int k = 0;
			while(ent[k].e && strncmp(a, ent[k].e, strlen(ent[k].e)) != 0) k++;
			if(ent[k].e) {
				*w++ = ent[k].c;
				a += strlen(ent[k].e);
				continue;
			}
		}
		/* C0, DEL und C1 (UTF-8 C2 80..9F) weglassen */
		if(c == 0xc2 && a + 1 < b && (unsigned char)a[1] >= 0x80 && (unsigned char)a[1] <= 0x9f) {
			a += 2;
			continue;
		}
		if(c >= 0x20 && c != 0x7f) {
			*w++ = (char)c;
		}
		a++;
	}
	*w = '\0';
	return r;
}

/* RFC-822-Datum des Feeds ("Tue, 01 Dec 2026 12:00:00 +0000") */
static time_t parse_date(const char *s)
{
	static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	struct tm tm = { 0 };
	char mon[4] = "";
	const char *m, *p = strchr(s, ',');
	int year;
	if(sscanf(p ? p + 1 : s, "%d %3s %d %d:%d:%d", &tm.tm_mday, mon, &year,
				&tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6 ||
			strlen(mon) != 3 || !(m = strstr(months, mon))) {
		return 0;
	}
	tm.tm_mon = (int)(m - months) / 3;
	tm.tm_year = year - 1900;
	return timegm(&tm);
}

/* upgrade = 1: vor -Syu, ohne Arch-Pakete still; 0: -Pw, dann alles zeigen */
int rc_news(int upgrade)
{
	const colstr_t *c = &config->colstr;
	time_t base = arch_baseline();
	char *body = NULL;
	long status = 0;
	int n = 0;

	if(upgrade && !base) {
		return 0;
	}
	if(aur_http_get(R.ctx, R.newsurl, &body, NULL, &status) != 0) {
		rc_warn(_("could not fetch Arch news: %s\n"), R.ctx->error);
		return 1;
	}
	if(status >= 400) {
		rc_warn(_("could not fetch Arch news: %s\n"), R.newsurl);
		free(body);
		return 1;
	}
	for(const char *s = body; (s = strstr(s, "<item>")); ) {
		const char *end = strstr(s, "</item>");
		char *title, *link, *date;
		time_t t;
		if(!end) {
			break;
		}
		title = xml_field(s, end, "title");
		link = xml_field(s, end, "link");
		date = xml_field(s, end, "pubDate");
		t = date ? parse_date(date) : 0;
		if(title && (!t || t > base)) {
			char day[16] = "";
			struct tm tm;
			if(t && gmtime_r(&t, &tm)) {
				strftime(day, sizeof(day), "%Y-%m-%d", &tm);
			}
			if(!n++) {
				rc_msg(_("Arch news since your last upgrade - read before upgrading:\n"));
			}
			printf("   %s%s%s %s\n", c->title, day, c->nocolor, title);
			if(link) {
				printf("      %s\n", link);
			}
		}
		free(title);
		free(link);
		free(date);
		s = end;
	}
	if(!n && !upgrade) {
		fputs(_("no Arch news since your last upgrade\n"), stdout);
	}
	free(body);
	fflush(stdout);
	return 0;
}
