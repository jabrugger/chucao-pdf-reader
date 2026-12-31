#pragma once
// Release metadata. Update these values when preparing a new release.
#define CHUCAO_VERSION_STRING "0.2.29"
#define CHUCAO_VERSION_NUMBERS 0,2,29,0
#define CHUCAO_AUTHOR "Jorge Andrés Brugger"
#define CHUCAO_EMAIL "jbrugger@ideaworks.com.ar"
#define CHUCAO_RELEASE_DATE "31/12/2026"
// Page shown to the user. The updater uses CHUCAO_REPOSITORY.
#define CHUCAO_WEBSITE "https://ideaworks.com.ar/software/chucao/"
#define CHUCAO_REPOSITORY "https://github.com/jabrugger/chucao-pdf-reader"
#define CHUCAO_WIDE_IMPL(value) L##value
#define CHUCAO_WIDE(value) CHUCAO_WIDE_IMPL(value)
