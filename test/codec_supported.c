#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codec_supported.h"

bool
codec_supported (const struct akbase64_codec *codec)
{
	char envVariable[32];

	// The codec can be skipped by setting an environment variable.
	sprintf(envVariable, "BASE64_TEST_SKIP_%s", codec->name);
	const char *envOverride = getenv(envVariable);
	if ((envOverride != NULL) && (strcmp(envOverride, "1") == 0)) {
		return false;
	}

	return codec->avail;
}
