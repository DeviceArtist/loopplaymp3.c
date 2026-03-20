#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <mpg123.h>
#include <ao/ao.h>
#include <time.h>
#include <linux/limits.h>

#define BUFFER_SIZE 1024 * 16 // 16KB audio buffer
#define SCAN_INTERVAL 30      // Rescan directory every 30 seconds (optional)

// Global list to store MP3 file paths
char **mp3_files = NULL;
int file_count = 0;
int current_file = 0;
time_t last_scan = 0;

// Function declarations
void scan_directory(const char *path);
void play_mp3(const char *filename);
void cleanup_resources(void);

int main(int argc, char *argv[])
{
    // Validate command line arguments
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s <mp3_directory>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Check if target directory exists
    if (access(argv[1], F_OK | R_OK) != 0)
    {
        perror("Error accessing directory");
        return EXIT_FAILURE;
    }

    // Initialize cleanup handler
    atexit(cleanup_resources);

    // Initialize audio libraries
    mpg123_init();
    ao_initialize();
    scan_directory(argv[1]);

    // Infinite playback loop
    while (1)
    {
        // Rescan directory periodically to detect new files
        time_t now = time(NULL);
        if (now - last_scan >= SCAN_INTERVAL)
        {
            
            last_scan = now;
        }

        // Play next file in sequence
        if (file_count > 0)
        {
            play_mp3(mp3_files[current_file]);
            // current_file = (current_file + 1) % file_count;  // Loop back to start
            current_file = (current_file + 1);
            if (current_file > current_file)
            {
                current_file = 0;
            }
        }
        else
        {
            fprintf(stderr, "No MP3 files found in directory. Retrying in %d seconds...\n", SCAN_INTERVAL);
            sleep(SCAN_INTERVAL);
        }
    }

    return EXIT_SUCCESS;
}

/**
 * Recursively scan directory for MP3 files and populate global file list
 * @param path Target directory path
 */
void scan_directory(const char *path)
{
    DIR *dir = opendir(path);
    if (!dir)
    {
        perror("Failed to open directory");
        return;
    }

    struct dirent *entry;
    char full_path[PATH_MAX];

    // Free existing file list before rescanning
    if (mp3_files != NULL)
    {
        for (int i = 0; i < file_count; i++)
        {
            free(mp3_files[i]);
        }
        free(mp3_files);
        mp3_files = NULL;
        file_count = 0;
        current_file = 0;
    }

    // Traverse directory entries
    while ((entry = readdir(dir)) != NULL)
    {
        // Skip current and parent directory entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        // Build full path to entry
        snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);

        // Check if entry is a directory
        if (entry->d_type == DT_DIR)
        {
            scan_directory(full_path); // Recursively scan subdirectory
        }
        // Check if entry is a file with .mp3 extension (case-insensitive)
        else if (entry->d_type == DT_REG)
        {
            char *ext = strrchr(entry->d_name, '.');
            if (ext != NULL && (strcmp(ext, ".mp3") == 0 || strcmp(ext, ".MP3") == 0))
            {
                // Expand file list and add new path
                mp3_files = realloc(mp3_files, sizeof(char *) * (file_count + 1));
                if (!mp3_files)
                {
                    perror("Failed to allocate memory for file list");
                    closedir(dir);
                    return;
                }
                mp3_files[file_count] = strdup(full_path);
                file_count++;
            }
        }
    }

    closedir(dir);
    printf("Scanned directory: Found %d MP3 files\n", file_count);
}

/**
 * Play a single MP3 file using libmpg123 and libao
 * @param filename Path to MP3 file
 */
void play_mp3(const char *filename)
{
    int err;
    mpg123_handle *mh = mpg123_new(NULL, &err);
    if (!mh)
    {
        fprintf(stderr, "Failed to initialize mpg123 handle: %s\n", mpg123_plain_strerror(err));
        return;
    }

    // Open MP3 file for decoding
    if (mpg123_open(mh, filename) != MPG123_OK)
    {
        fprintf(stderr, "Failed to open file: %s\n", filename);
        mpg123_delete(mh);
        return;
    }

    // Get audio format parameters
    long rate;
    int channels, encoding;
    mpg123_getformat(mh, &rate, &channels, &encoding);

    // Open audio output device
    ao_sample_format format = {0};
    format.bits = mpg123_encsize(encoding) * 8;
    format.rate = rate;
    format.channels = channels;
    format.byte_format = AO_FMT_NATIVE;
    format.matrix = NULL;

    int driver = ao_default_driver_id();
    ao_device *dev = ao_open_live(driver, &format, NULL);
    if (!dev)
    {
        fprintf(stderr, "Failed to open audio device\n");
        mpg123_close(mh);
        mpg123_delete(mh);
        return;
    }

    printf("Now playing: %s\n", filename);

    // Decode and play audio in chunks
    unsigned char *buffer = malloc(BUFFER_SIZE);
    size_t bytes_read;
    while (mpg123_read(mh, buffer, BUFFER_SIZE, &bytes_read) == MPG123_OK)
    {
        ao_play(dev, (char *)buffer, bytes_read);
    }

    // Cleanup resources for this file
    free(buffer);
    ao_close(dev);
    mpg123_close(mh);
    mpg123_delete(mh);
}

/**
 * Cleanup all allocated resources on program exit
 */
void cleanup_resources(void)
{
    printf("\nCleaning up resources...\n");

    // Free MP3 file list
    if (mp3_files != NULL)
    {
        for (int i = 0; i < file_count; i++)
        {
            free(mp3_files[i]);
        }
        free(mp3_files);
    }

    // Shutdown audio libraries
    ao_shutdown();
    mpg123_exit();
}
