#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <curl/curl.h>

#define MAIN_POOL 35
#define MAIN_PICKS 7
#define PB_POOL 20
#define MAX_EXTRACTED_NUMS 2000

struct MemoryStruct {
    char *memory;
    size_t size;
};

static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if (!ptr) return 0;

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = 0;

    return realsize;
}

void sort_array(int arr[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

int main(void) {
    CURL *curl_handle;
    CURLcode res;

    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;

    curl_global_init(CURL_GLOBAL_ALL);
    curl_handle = curl_easy_init();

    // Live public page containing recent Australian Powerball draws
    const char *url = "https://australia.national-lottery.com/powerball/past-results";

    printf("Connecting to %s...\n", url);

    curl_easy_setopt(curl_handle, CURLOPT_URL, url);
    curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, (void *)&chunk);
    // Use a standard browser User-Agent so the server doesn't reject the request
    curl_easy_setopt(curl_handle, CURLOPT_USERAGENT, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36");
    curl_easy_setopt(curl_handle, CURLOPT_FOLLOWLOCATION, 1L);

    res = curl_easy_perform(curl_handle);

    if (res != CURLE_OK) {
        fprintf(stderr, "Download failed: %s\n", curl_easy_strerror(res));
        curl_easy_cleanup(curl_handle);
        free(chunk.memory);
        curl_global_cleanup();
        return 1;
    }

    // Parse HTML for ball elements (typically rendered inside class="ball" or similar <li> tags)
    int extracted[MAX_EXTRACTED_NUMS];
    int count = 0;
    char *cursor = chunk.memory;

    while ((cursor = strstr(cursor, "ball")) != NULL && count < MAX_EXTRACTED_NUMS) {
        // Move forward to the closing '>' of the opening tag
        char *tag_end = strchr(cursor, '>');
        if (!tag_end) break;
        tag_end++;

        // Skip any whitespace
        while (*tag_end && isspace((unsigned char)*tag_end)) tag_end++;

        // Check if a number sits immediately inside the tag
        if (isdigit((unsigned char)*tag_end)) {
            int val = atoi(tag_end);
            if (val >= 1 && val <= MAIN_POOL) {
                extracted[count++] = val;
            }
        }
        cursor = tag_end;
    }

    // Each draw consists of 8 numbers: 7 main balls + 1 Powerball
    int total_draws = count / 8;
    int main_freq[MAIN_POOL + 1] = {0};
    int pb_freq[PB_POOL + 1] = {0};

    for (int d = 0; d < total_draws; d++) {
        int base = d * 8;
        for (int i = 0; i < MAIN_PICKS; i++) {
            main_freq[extracted[base + i]]++;
        }
        int pb = extracted[base + 7];
        if (pb >= 1 && pb <= PB_POOL) {
            pb_freq[pb]++;
        }
    }

    if (total_draws == 0) {
        printf("Could not parse draw balls. The site's HTML structure may have updated.\n");
    } else {
        // Find top 7 main numbers
        int hot_main[MAIN_PICKS];
        int visited[MAIN_POOL + 1] = {0};

        for (int p = 0; p < MAIN_PICKS; p++) {
            int max_c = -1, best = 1;
            for (int num = 1; num <= MAIN_POOL; num++) {
                if (!visited[num] && main_freq[num] > max_c) {
                    max_c = main_freq[num];
                    best = num;
                }
            }
            hot_main[p] = best;
            visited[best] = 1;
        }
        sort_array(hot_main, MAIN_PICKS);

        // Find top Powerball
        int hot_pb = 1, max_pb = -1;
        for (int num = 1; num <= PB_POOL; num++) {
            if (pb_freq[num] > max_pb) {
                max_pb = pb_freq[num];
                hot_pb = num;
            }
        }

        printf("\n--- Live Analysis (%d Recent Draws Parsed) ---\n", total_draws);
        printf("Hottest Main Numbers: ");
        for (int i = 0; i < MAIN_PICKS; i++) {
            printf("%02d ", hot_main[i]);
        }
        printf("| Hottest Powerball: %02d\n", hot_pb);
    }

    curl_easy_cleanup(curl_handle);
    free(chunk.memory);
    curl_global_cleanup();

    return 0;
}
