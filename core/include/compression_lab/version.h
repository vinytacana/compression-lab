#ifndef COMPRESSION_LAB_VERSION_H
#define COMPRESSION_LAB_VERSION_H

#define COMPRESSION_LAB_VERSION_MAJOR 0
#define COMPRESSION_LAB_VERSION_MINOR 1
#define COMPRESSION_LAB_VERSION_PATCH 0
#define COMPRESSION_LAB_VERSION_STRING "0.1.0"

/**
 * Returns the semantic version string of the Compression Lab core library.
 */
const char *clab_version_string(void);

/**
 * Returns the major semantic version component.
 */
int clab_version_major(void);

/**
 * Returns the minor semantic version component.
 */
int clab_version_minor(void);

/**
 * Returns the patch semantic version component.
 */
int clab_version_patch(void);

#endif /* COMPRESSION_LAB_VERSION_H */
