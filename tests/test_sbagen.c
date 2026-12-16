#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int sbagen_init(void);
int sbagen_set_parameters(int rate, int prate, int fade, const char *roll);
int sbagen_parse_seq(const char *seq);
int sbagen_run(void);
void sbagen_free_seq(void);
void sbagen_exit(void);
char *sbagen_get_error(void);

static int parse(const char *sequence, int valid)
{
	if (sbagen_init() < 0)
		return 1;
	int result = sbagen_parse_seq(sequence);
	if ((result == 0) != valid) {
		fprintf(stderr, "Unexpected parse result: %s\n", sbagen_get_error());
		sbagen_free_seq();
		sbagen_exit();
		return 1;
	}
	sbagen_free_seq();
	sbagen_exit();
	return 0;
}

static int render(const char *sequence, long expected_bytes)
{
	const char *directory = getenv("TMPDIR");
	if (!directory)
		directory = "/tmp";
	char path[4096];
	if (snprintf(path, sizeof(path), "%s/sbagen-test-XXXXXX", directory) >= (int)sizeof(path))
		return 1;
	int output = mkstemp(path);
	if (output >= 0)
		unlink(path);
	int saved_stdout = dup(STDOUT_FILENO);
	if (output < 0 || saved_stdout < 0 || dup2(output, STDOUT_FILENO) < 0) {
		perror("Could not capture audio");
		return 1;
	}
	int result = sbagen_init();
	if (!result)
		result = sbagen_set_parameters(44100, 0, 1, NULL);
	if (!result)
		result = sbagen_parse_seq(sequence);
	if (!result)
		result = sbagen_run();
	long bytes = lseek(STDOUT_FILENO, 0, SEEK_CUR);
	dup2(saved_stdout, STDOUT_FILENO);
	close(saved_stdout);
	close(output);
	sbagen_free_seq();
	sbagen_exit();
	if (result || bytes != expected_bytes) {
		fprintf(stderr, "Render failed: %s (%ld bytes, expected %ld)\n",
			sbagen_get_error(), bytes, expected_bytes);
		return 1;
	}
	return 0;
}

static int parse_file(const char *path)
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return 1;
	fseek(file, 0, SEEK_END);
	long size = ftell(file);
	rewind(file);
	char *text = malloc(size + 1);
	if (!text || fread(text, 1, size, file) != (size_t)size)
		return 1;
	text[size] = 0;
	fclose(file);
	int result = parse(text, 1);
	if (result)
		fprintf(stderr, "Failed: %s\n", path);
	free(text);
	return result;
}

int main(int argc, char **argv)
{
	const char *wave = "wave01: 0 1 0 -1\ntone: 440+10/30\nNOW tone\n+00:00:01 tone\n";
	int failed = parse("# empty sequence\n", 0);
	failed |= parse("wave01: 0 x\n", 0);
	failed |= parse(wave, 1);
	failed |= parse(wave, 1);
	failed |= render("tone: 440+10/30\nNOW tone\n+00:00:01 tone\n", 176400);
	failed |= render("tone: 440+10/30\n00:00:05 tone\n00:00:07 tone\n", 352800);
	for (int i = 1; i < argc; i++)
		failed |= parse_file(argv[i]);
	if (!failed)
		fprintf(stderr, "Native tests passed; parsed %d supplied SBG files.\n", argc - 1);
	return failed;
}
