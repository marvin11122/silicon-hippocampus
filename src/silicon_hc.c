// silicon_hc.c
// Full implementation with all brain regions and Clifford Algebra

#include "silicon_hc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <ctype.h>
#include <vulkan/vulkan.h>
#include <llama.h>

#define SOCK_PATH_DEFAULT "/run/silicon-hc.sock"
#define STATE_PATH_DEFAULT "/var/lib/silicon-hc/state.bin"

static char sock_path[108] = SOCK_PATH_DEFAULT;
static char state_path[512] = STATE_PATH_DEFAULT;
static int embed_hash;

static int env_flag(const char *name, int fallback) {
    const char *v = getenv(name);
    if (!v || !v[0]) return fallback;
    if (v[0] == '0' || v[0] == 'n' || v[0] == 'N' || v[0] == 'f' || v[0] == 'F') return 0;
    return 1;
}

static void load_runtime_config(void) {
    const char *sock = getenv("SHC_SOCK");
    const char *state = getenv("SHC_STATE");
    const char *embed = getenv("SHC_EMBED");
    if (sock && sock[0]) {
        strncpy(sock_path, sock, sizeof(sock_path) - 1);
        sock_path[sizeof(sock_path) - 1] = '\0';
    }
    if (state && state[0]) {
        strncpy(state_path, state, sizeof(state_path) - 1);
        state_path[sizeof(state_path) - 1] = '\0';
    }
    embed_hash = (embed && strcmp(embed, "hash") == 0);
}

// ─── XORSHIFT RNG ────────────────────────────────────────────────
static uint64_t rng_state[2] = {0x123456789ABCDEF0ULL, 0xFEDCBA9876543210ULL};

static inline uint64_t xorshift128plus(void) {
    uint64_t x = rng_state[0];
    uint64_t y = rng_state[1];
    rng_state[0] = y;
    x ^= x << 23;
    rng_state[1] = x ^ y ^ (x >> 17) ^ (y >> 26);
    return rng_state[1] + y;
}

static inline float rng_float(void) {
    return (xorshift128plus() >> 11) * (1.0f / (1ULL << 53));
}

static inline float rng_gaussian(void) {
    float u1 = rng_float();
    float u2 = rng_float();
    return sqrtf(-2.0f * logf(u1 + 0.001f)) * cosf(2.0f * M_PI * u2);
}

// ─── VULKAN UTILITIES ────────────────────────────────────────────
static void vk_check(VkResult r, const char *where) {
    if (r != VK_SUCCESS) {
        fprintf(stderr, "[VK_ERR] %s: %d\n", where, r);
        exit(1);
    }
}

static VkShaderModule load_spirv(VkDevice dev, const char *path) __attribute__((unused));
static VkShaderModule load_spirv(VkDevice dev, const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "[!] Cannot load %s\n", path);
        return VK_NULL_HANDLE;
    }
    off_t size = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    uint32_t *code = malloc(size);
    read(fd, code, size);
    close(fd);

    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = size,
        .pCode = code
    };
    VkShaderModule mod;
    vk_check(vkCreateShaderModule(dev, &smci, NULL, &mod), "shader");
    free(code);
    return mod;
}

static void create_buffer(VkDevice dev, VkPhysicalDevice phys,
                          VkDeviceSize size, VkBufferUsageFlags usage,
                          VkMemoryPropertyFlags mem_flags,
                          VkBuffer *buf, VkDeviceMemory *mem, void **ptr) {
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };
    vk_check(vkCreateBuffer(dev, &bci, NULL, buf), "buffer");

    VkMemoryRequirements mem_req;
    vkGetBufferMemoryRequirements(dev, *buf, &mem_req);

    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(phys, &mem_props);

    uint32_t mem_type = 0;
    for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
        if ((mem_req.memoryTypeBits & (1 << i)) &&
            (mem_props.memoryTypes[i].propertyFlags & mem_flags) == mem_flags) {
            mem_type = i;
            break;
        }
    }

    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mem_req.size,
        .memoryTypeIndex = mem_type
    };
    vk_check(vkAllocateMemory(dev, &mai, NULL, mem), "memory");
    vkBindBufferMemory(dev, *buf, *mem, 0);

    if (ptr && (mem_flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
        vkMapMemory(dev, *mem, 0, size, 0, ptr);
    }
}

static void create_compute_pipeline(VkDevice dev, VkShaderModule shader,
                                    VkPipelineLayout *layout, VkPipeline *pipeline,
                                    uint32_t push_size) __attribute__((unused));
static void create_compute_pipeline(VkDevice dev, VkShaderModule shader,
                                    VkPipelineLayout *layout, VkPipeline *pipeline,
                                    uint32_t push_size) {
    VkPushConstantRange pcr = {
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = push_size
    };
    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pcr
    };
    vk_check(vkCreatePipelineLayout(dev, &plci, NULL, layout), "layout");

    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = shader,
            .pName = "main"
        },
        .layout = *layout
    };
    vk_check(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, NULL, pipeline), "pipeline");
}

void shc_clifford_rotate(silicon_hc_t *shc, multivector_t *mv, float angle, int plane) {
    (void)shc;
    clifford_rotate(mv, angle, plane);
}

float shc_clifford_similarity(const multivector_t *a, const multivector_t *b) {
    return clifford_similarity(a, b);
}

// ─── BRAIN REGION CONTROL ────────────────────────────────────────
void shc_set_arousal(silicon_hc_t *shc, float level) {
    shc->brain.chemistry.norepinephrine = fmaxf(0.0f, fminf(1.0f, level));
    shc->brain.thalamus.arousal_threshold = 1.0f - level * 0.5f;
    shc->brain.reticular.consciousness = level;
}

void shc_set_emotion(silicon_hc_t *shc, float joy, float fear, float surprise, float disgust) {
    shc->brain.amygdala.emotional_tag[0] = joy;
    shc->brain.amygdala.emotional_tag[1] = fear;
    shc->brain.amygdala.emotional_tag[2] = surprise;
    shc->brain.amygdala.emotional_tag[3] = disgust;

    // Update chemistry
    shc->brain.chemistry.dopamine = joy * 0.8f + surprise * 0.2f;
    shc->brain.chemistry.serotonin = 1.0f - fear * 0.5f - disgust * 0.3f;
    shc->brain.chemistry.gaba = fear * 0.6f + disgust * 0.4f;
}

void shc_pfc_direct(silicon_hc_t *shc, const char *goal) {
    // Convert goal text to embedding and set as PFC goal vector
    // Simplified: hash-based for now
    uint64_t h = 0xCBF29CE484222325ULL;
    for (const char *p = goal; *p; p++) {
        h ^= (unsigned char)*p;
        h *= 0x100000001B3ULL;
    }
    rng_state[0] = h;
    rng_state[1] = h ^ 0xFEDCBA9876543210ULL;

    for (int i = 0; i < INPUT_DIM; i++) {
        shc->brain.pfc.goal_vector[i] = rng_gaussian() * 0.1f;
    }

    // Normalize
    float norm = 0;
    for (int i = 0; i < INPUT_DIM; i++) norm += shc->brain.pfc.goal_vector[i] * shc->brain.pfc.goal_vector[i];
    norm = sqrtf(norm);
    if (norm > 0) for (int i = 0; i < INPUT_DIM; i++) shc->brain.pfc.goal_vector[i] /= norm;
}

void shc_thalamus_gate(silicon_hc_t *shc, float threshold) {
    shc->brain.thalamus.arousal_threshold = threshold;
}

// ─── LLAMA EMBEDDING ───────────────────────────────────────────
static void hash_embedding(const char *text, float *out) {
    memset(out, 0, INPUT_DIM * sizeof(float));
    const char *p = text;
    while (*p) {
        while (*p && !isalnum((unsigned char)*p)) p++;
        const char *start = p;
        while (*p && isalnum((unsigned char)*p)) p++;
        int len = (int)(p - start);
        if (len < 4) continue;
        uint64_t h = 14695981039346656037ULL;
        for (int i = 0; i < len; i++) {
            unsigned char c = (unsigned char)tolower((unsigned char)start[i]);
            h ^= c;
            h *= 1099511628211ULL;
        }
        out[h % INPUT_DIM] += (h & 0x100ULL) ? -1.0f : 1.0f;
    }
    float norm = 0.0f;
    for (int j = 0; j < INPUT_DIM; j++) norm += out[j] * out[j];
    norm = sqrtf(norm);
    if (norm > 0.0f) {
        for (int j = 0; j < INPUT_DIM; j++) out[j] /= norm;
    }
}

static void text_to_embedding(silicon_hc_t *shc, const char *text, float *out) {
    if (embed_hash || !shc->llama_model) {
        hash_embedding(text, out);
        return;
    }
    llama_token tokens[512];
    const struct llama_vocab * vocab = llama_model_get_vocab(shc->llama_model);
    int n_tokens = llama_tokenize(vocab, text, (int32_t)strlen(text), tokens, 512, true, true);
    if (n_tokens < 0) {
        memset(out, 0, INPUT_DIM * sizeof(float));
        return;
    }

    // Get embeddings
    llama_batch batch = llama_batch_init(n_tokens, 0, 1);
    for (int i = 0; i < n_tokens; i++) {
        batch.token[i] = tokens[i];
        batch.pos[i] = i;
        batch.n_seq_id[i] = 1;
        batch.seq_id[i][0] = 0;
        batch.logits[i] = (i == n_tokens - 1);
    }
    batch.n_tokens = n_tokens;

    llama_memory_clear(llama_get_memory(shc->llama_ctx), true);
    if (llama_decode(shc->llama_ctx, batch) != 0) {
        fprintf(stderr, "[!] llama_decode failed\n");
        memset(out, 0, INPUT_DIM * sizeof(float));
        llama_batch_free(batch);
        return;
    }
    const float *embed = llama_get_embeddings_seq(shc->llama_ctx, 0);
    if (!embed) embed = llama_get_embeddings_ith(shc->llama_ctx, -1);
    int n_embd = llama_model_n_embd(shc->llama_model);

    memset(out, 0, INPUT_DIM * sizeof(float));
    if (embed && n_embd > 0) {
        /* One pooled vector, or the last token. Fold every coordinate into 64 bins. */
        for (int j = 0; j < n_embd; j++) out[j % INPUT_DIM] += embed[j];
    }

    // Normalize
    float norm = 0;
    for (int j = 0; j < INPUT_DIM; j++) norm += out[j] * out[j];
    norm = sqrtf(norm);
    if (norm > 0) for (int j = 0; j < INPUT_DIM; j++) out[j] /= norm;

    llama_batch_free(batch);
    if (getenv("SHC_TRACE")) {
        float sum = 0.0f;
        for (int j = 0; j < INPUT_DIM; j++) sum += out[j];
        fprintf(stderr, "[TRACE] embed sum=%.6f e0=%.4f e1=%.4f n=%d text=%.40s\n",
                sum, out[0], out[1], n_tokens, text);
    }
}

// ─── CORE OPERATIONS ────────────────────────────────────────────
void shc_burn(silicon_hc_t *shc, const char *text) {
    float embedding[INPUT_DIM];
    text_to_embedding(shc, text, embedding);

    // Thalamic gating: only burn if salient enough
    float salience = 0;
    for (int i = 0; i < INPUT_DIM; i++) salience += embedding[i] * embedding[i];
    salience = sqrtf(salience);

    if (salience < shc->brain.thalamus.arousal_threshold && shc->use_thalamus) {
        printf("[THALAMUS] Blocked low-salience input (%.3f < %.3f)\n", 
               salience, shc->brain.thalamus.arousal_threshold);
        return;
    }

    // PFC inhibition check
    if (shc->use_pfc) {
        float alignment = 0;
        for (int i = 0; i < INPUT_DIM; i++) alignment += embedding[i] * shc->brain.pfc.goal_vector[i];
        if (alignment < -0.5f) {
            printf("[PFC] Inhibited anti-goal pattern (align=%.3f)\n", alignment);
            return;
        }
    }

    // Emotional tagging
    float emotion[EMOTION_DIM] = {0};
    if (shc->use_emotion) {
        memcpy(emotion, shc->brain.amygdala.emotional_tag, sizeof(emotion));
    }

    // Clifford rotation (conceptual orientation)
    if (shc->use_clifford) {
        clifford_input_t *ci = (clifford_input_t*)embedding;
        for (int i = 0; i < INPUT_DIM / CLIFFORD_DIM; i++) {
            shc_clifford_rotate(shc, &ci->data[i], 
                               shc->brain.hippocampus.theta_phase, i % 3);
        }
    }

    // Store memory
    pthread_rwlock_wrlock(&shc->lock);
    if (shc->memory_count < MAX_MEMORIES) {
        uint32_t idx = shc->memory_count;
        memcpy(shc->memories[idx].encoding.vector, embedding, INPUT_DIM * sizeof(float));
        strncpy(shc->memories[idx].text, text, 1023);
        shc->memories[idx].timestamp = time(NULL);
        shc->memories[idx].access_count = 0;
        memcpy(shc->memories[idx].emotional_valence, emotion, sizeof(emotion));

        // Compute PFC alignment
        float align = 0;
        for (int i = 0; i < INPUT_DIM; i++) {
            align += embedding[i] * shc->brain.pfc.goal_vector[i];
        }
        shc->memories[idx].pfc_goal_alignment = align;

        // Clifford orientation
        if (shc->use_clifford) {
            clifford_input_t *ci = (clifford_input_t*)embedding;
            shc->memories[idx].orientation = ci->data[0];
        }

        shc->memory_count++;
        printf("[BURN] Memory %u burned (salience=%.3f, emotion=[%.2f,%.2f,%.2f,%.2f])\n",
               idx, salience, emotion[0], emotion[1], emotion[2], emotion[3]);
    }
    pthread_rwlock_unlock(&shc->lock);

    // Update cerebellum prediction
    if (shc->use_cerebellum) {
        for (int i = 0; i < INPUT_DIM; i++) {
            float err = embedding[i] - shc->brain.cerebellum.predicted_next[i];
            shc->brain.cerebellum.error_signal[i] = err;
            // Simple prediction update
            shc->brain.cerebellum.predicted_next[i] = embedding[i] * 0.7f + 
                                                         shc->brain.cerebellum.predicted_next[i] * 0.3f;
        }
        shc->brain.cerebellum.tick++;
    }

    // Update theta phase (hippocampal oscillation)
    shc->brain.hippocampus.theta_phase += 0.1f;
    if (shc->brain.hippocampus.theta_phase > 2.0f * M_PI) 
        shc->brain.hippocampus.theta_phase -= 2.0f * M_PI;
}

char* shc_recall(silicon_hc_t *shc, const char *cue) {
    static char result[1024];
    float cue_emb[INPUT_DIM];
    text_to_embedding(shc, cue, cue_emb);

    // Apply thalamic gating to cue
    if (shc->use_thalamus) {
        float gate = 0;
        for (int i = 0; i < INPUT_DIM; i++) gate += cue_emb[i] * cue_emb[i];
        gate = sqrtf(gate);
        if (gate < shc->brain.thalamus.arousal_threshold * 0.5f) {
            strcpy(result, "[THALAMUS] Cue too weak to trigger recall");
            return result;
        }
    }

    pthread_rwlock_rdlock(&shc->lock);

    float best_score = -1e9f;
    int best_idx = -1;

    for (uint32_t i = 0; i < shc->memory_count; i++) {
        float score = 0;

        // Base cosine similarity
        float dot = 0, norm_m = 0, norm_c = 0;
        for (int j = 0; j < INPUT_DIM; j++) {
            dot += shc->memories[i].encoding.vector[j] * cue_emb[j];
            norm_m += shc->memories[i].encoding.vector[j] * shc->memories[i].encoding.vector[j];
            norm_c += cue_emb[j] * cue_emb[j];
        }
        score = dot / (sqrtf(norm_m) * sqrtf(norm_c) + 1e-8f);

        // Emotional modulation
        if (shc->use_emotion) {
            float emo_sim = 0;
            for (int j = 0; j < EMOTION_DIM; j++) {
                emo_sim += shc->memories[i].emotional_valence[j] * shc->brain.amygdala.emotional_tag[j];
            }
            score += emo_sim * 0.3f;
        }

        // PFC goal alignment boost
        if (shc->use_pfc) {
            score += shc->memories[i].pfc_goal_alignment * 0.2f;
        }

        // Clifford similarity (orientation in conceptual space)
        if (shc->use_clifford) {
            clifford_input_t *ci_cue = (clifford_input_t*)cue_emb;
            float cliff_sim = shc_clifford_similarity(&shc->memories[i].orientation, &ci_cue->data[0]);
            score += cliff_sim * 0.15f;
        }

        // Recency boost
        score += shc_recency_bonus(shc->memories[i].timestamp, (uint64_t)time(NULL));

        // Access count boost (frequently accessed = important)
        score += logf(1 + shc->memories[i].access_count) * 0.05f;

        if (getenv("SHC_TRACE")) {
            fprintf(stderr, "[TRACE] i=%u cosine=%.6f total=%.6f access=%u\n",
                    i, dot / (sqrtf(norm_m) * sqrtf(norm_c) + 1e-8f), score,
                    shc->memories[i].access_count);
        }
        if (score > best_score) {
            best_score = score;
            best_idx = i;
        }
    }

    if (best_idx >= 0) {
        shc->memories[best_idx].access_count++;
        strncpy(result, shc->memories[best_idx].text, 1023);
        printf("[RECALL] Memory %u (score=%.3f): %.60s...\n", best_idx, best_score, result);
    } else {
        strcpy(result, "VOID");
    }

    pthread_rwlock_unlock(&shc->lock);
    return result;
}

// ─── SLEEP / CONSOLIDATION ─────────────────────────────────────
void shc_consolidate(silicon_hc_t *shc) {
    printf("[RETICULAR] Entering REM consolidation...\n");
    shc->brain.reticular.REM_mode = true;
    shc->REM_sleep = true;

    // During REM: replay memories with high emotional valence
    // Strengthen CA3 weights (Hebbian replay)
    pthread_rwlock_wrlock(&shc->lock);

    for (uint32_t i = 0; i < shc->memory_count; i++) {
        float emotional_intensity = 0;
        for (int j = 0; j < EMOTION_DIM; j++) {
            emotional_intensity += fabsf(shc->memories[i].emotional_valence[j]);
        }

        if (emotional_intensity > 1.5f) {
            // High-emotion memory gets replayed and consolidated
            if (shc->memories[i].consolidation_level < 10)
                shc->memories[i].consolidation_level++;

            // In real implementation: update CA3 weights via GPU
            printf("[REM] Consolidating memory %u (level=%u, emotion=%.2f)\n",
                   i, shc->memories[i].consolidation_level, emotional_intensity);
        }
    }

    pthread_rwlock_unlock(&shc->lock);

    shc->brain.reticular.REM_mode = false;
    shc->REM_sleep = false;
    printf("[RETICULAR] Consolidation complete. Consciousness restored.\n");
}

// ─── PERSISTENCE ────────────────────────────────────────────────
void shc_save_state(silicon_hc_t *shc, const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("save_state");
        return;
    }

    pthread_rwlock_rdlock(&shc->lock);

    // Write header
    uint64_t magic = 0x53494C49434F4E33ULL;  // "SILICON3"
    write(fd, &magic, sizeof(magic));
    write(fd, &shc->memory_count, sizeof(shc->memory_count));
    write(fd, &shc->brain, sizeof(shc->brain));

    // Write memories
    for (uint32_t i = 0; i < shc->memory_count; i++) {
        write(fd, &shc->memories[i], sizeof(memory_slot_t));
    }

    pthread_rwlock_unlock(&shc->lock);
    close(fd);
    printf("[+] State saved to %s (%u memories)\n", path, shc->memory_count);
}

void shc_load_state(silicon_hc_t *shc, const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("[!] No state file found at %s\n", path);
        return;
    }

    uint64_t magic;
    read(fd, &magic, sizeof(magic));
    if (magic != 0x53494C49434F4E33ULL) {
        printf("[!] Invalid state file\n");
        close(fd);
        return;
    }

    pthread_rwlock_wrlock(&shc->lock);

    read(fd, &shc->memory_count, sizeof(shc->memory_count));
    read(fd, &shc->brain, sizeof(shc->brain));

    for (uint32_t i = 0; i < shc->memory_count; i++) {
        read(fd, &shc->memories[i], sizeof(memory_slot_t));
    }

    pthread_rwlock_unlock(&shc->lock);
    close(fd);
    printf("[+] State loaded from %s (%u memories)\n", path, shc->memory_count);
}

// ─── VULKAN INITIALIZATION ─────────────────────────────────────
static void init_vulkan(silicon_hc_t *shc) {
    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "silicon-hc",
        .applicationVersion = VK_MAKE_VERSION(3, 0, 0),
        .apiVersion = VK_API_VERSION_1_2
    };

    VkInstanceCreateInfo inst_ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app
    };
    vk_check(vkCreateInstance(&inst_ci, NULL, &shc->instance), "instance");

    // Find discrete GPU
    uint32_t dev_count = 0;
    vkEnumeratePhysicalDevices(shc->instance, &dev_count, NULL);
    VkPhysicalDevice *devices = malloc(dev_count * sizeof(VkPhysicalDevice));
    vkEnumeratePhysicalDevices(shc->instance, &dev_count, devices);

    for (uint32_t i = 0; i < dev_count; i++) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(devices[i], &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            shc->physical = devices[i];
            printf("[+] GPU: %s\n", props.deviceName);
            break;
        }
    }
    if (!shc->physical) shc->physical = devices[0];
    free(devices);

    // Queue family
    uint32_t qf_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(shc->physical, &qf_count, NULL);
    VkQueueFamilyProperties *qfs = malloc(qf_count * sizeof(*qfs));
    vkGetPhysicalDeviceQueueFamilyProperties(shc->physical, &qf_count, qfs);
    for (uint32_t i = 0; i < qf_count; i++) {
        if (qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
            shc->queue_family = i;
            break;
        }
    }
    free(qfs);

    // Device
    float priority = 1.0f;
    VkDeviceQueueCreateInfo dqci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = shc->queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority
    };
    VkDeviceCreateInfo dev_ci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &dqci
    };
    vk_check(vkCreateDevice(shc->physical, &dev_ci, NULL, &shc->device), "device");
    vkGetDeviceQueue(shc->device, shc->queue_family, 0, &shc->queue);

    // Command pool
    VkCommandPoolCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = shc->queue_family,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT
    };
    vk_check(vkCreateCommandPool(shc->device, &cpci, NULL, &shc->cmd_pool), "cmd_pool");

    // Descriptor pool
    VkDescriptorPoolSize pool_sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 32}};
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 32,
        .poolSizeCount = 1,
        .pPoolSizes = pool_sizes
    };
    vk_check(vkCreateDescriptorPool(shc->device, &dpci, NULL, &shc->desc_pool), "desc_pool");

    // Create buffers
    create_buffer(shc->device, shc->physical, INPUT_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                  &shc->gpu.buf_input, &shc->gpu.mem_input, &shc->gpu.ptr_input);

    create_buffer(shc->device, shc->physical, HIDDEN_DIM * INPUT_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                  &shc->gpu.buf_dg, &shc->gpu.mem_dg, NULL);

    create_buffer(shc->device, shc->physical, HIDDEN_DIM * HIDDEN_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                  &shc->gpu.buf_core, &shc->gpu.mem_core, NULL);

    create_buffer(shc->device, shc->physical, HIDDEN_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                  &shc->gpu.buf_state, &shc->gpu.mem_state, &shc->gpu.ptr_state);

    create_buffer(shc->device, shc->physical, HIDDEN_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                  &shc->gpu.buf_next, &shc->gpu.mem_next, NULL);

    create_buffer(shc->device, shc->physical, MAX_MEMORIES * CLIFFORD_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                  &shc->gpu.buf_clifford, &shc->gpu.mem_clifford, NULL);

    create_buffer(shc->device, shc->physical, MAX_MEMORIES * EMOTION_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                  &shc->gpu.buf_emotion, &shc->gpu.mem_emotion, &shc->gpu.ptr_emotion);

    create_buffer(shc->device, shc->physical, INPUT_DIM * sizeof(float),
                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                  &shc->gpu.buf_pfc, &shc->gpu.mem_pfc, &shc->gpu.ptr_pfc);

    printf("[+] Vulkan initialized\n");
}

// ─── LLAMA INITIALIZATION ──────────────────────────────────────
static void init_llama(silicon_hc_t *shc, const char *model_path) {
    llama_backend_init();

    struct llama_model_params mparams = llama_model_default_params();
    const char *gpu_layers = getenv("SHC_GPU_LAYERS");
    mparams.n_gpu_layers = gpu_layers && gpu_layers[0] ? atoi(gpu_layers) : 99;

    shc->llama_model = llama_model_load_from_file(model_path, mparams);
    if (!shc->llama_model) {
        fprintf(stderr, "[!] Failed to load model from %s\n", model_path);
        exit(1);
    }

    struct llama_context_params cparams = llama_context_default_params();
    const char *n_ctx_env = getenv("SHC_N_CTX");
    const char *n_threads_env = getenv("SHC_THREADS");
    cparams.n_ctx = n_ctx_env && n_ctx_env[0] ? (uint32_t)atoi(n_ctx_env) : 8192;
    cparams.n_threads = n_threads_env && n_threads_env[0] ? atoi(n_threads_env) : 4;
    cparams.embeddings = true;

    shc->llama_ctx = llama_init_from_model(shc->llama_model, cparams);
    printf("[+] llama.cpp loaded: %s\n", model_path);
}

// ─── CONSTRUCTOR / DESTRUCTOR ─────────────────────────────────
silicon_hc_t* shc_create(const char *model_path, bool use_gpu) {
    silicon_hc_t *shc = calloc(1, sizeof(silicon_hc_t));

    pthread_rwlock_init(&shc->lock, NULL);

    // Default brain state
    shc->brain.reticular.consciousness = 0.8f;
    shc->brain.thalamus.arousal_threshold = 0.3f;
    shc->brain.cerebellum.learning_rate = 0.01f;
    shc->brain.reticular.circadian_phase = 0.0f;

    // Enable all regions by default
    shc->use_clifford = env_flag("SHC_CLIFFORD", 1);
    shc->use_emotion = env_flag("SHC_EMOTION", 1);
    shc->use_pfc = env_flag("SHC_PFC", 1);
    shc->use_thalamus = env_flag("SHC_THALAMUS", 1);
    shc->use_cerebellum = env_flag("SHC_CEREBELLUM", 1);

    if (use_gpu) {
        init_vulkan(shc);
    }

    if (!embed_hash) {
        init_llama(shc, model_path);
    } else {
        printf("[+] embedding=hash (no GGUF, no llama context)\n");
    }

    shc_load_state(shc, state_path);

    return shc;
}

void shc_destroy(silicon_hc_t *shc) {
    if (!shc) return;

    // Save state
    shc_save_state(shc, state_path);

    if (shc->device) {
    vkDestroyBuffer(shc->device, shc->gpu.buf_input, NULL);
    vkFreeMemory(shc->device, shc->gpu.mem_input, NULL);
    vkDestroyBuffer(shc->device, shc->gpu.buf_dg, NULL);
    vkFreeMemory(shc->device, shc->gpu.mem_dg, NULL);
    vkDestroyBuffer(shc->device, shc->gpu.buf_core, NULL);
    vkFreeMemory(shc->device, shc->gpu.mem_core, NULL);
    vkDestroyBuffer(shc->device, shc->gpu.buf_state, NULL);
    vkFreeMemory(shc->device, shc->gpu.mem_state, NULL);
    vkDestroyBuffer(shc->device, shc->gpu.buf_next, NULL);
    vkFreeMemory(shc->device, shc->gpu.mem_next, NULL);
    vkDestroyCommandPool(shc->device, shc->cmd_pool, NULL);
    vkDestroyDescriptorPool(shc->device, shc->desc_pool, NULL);
    vkDestroyDevice(shc->device, NULL);
    vkDestroyInstance(shc->instance, NULL);
    }

    if (shc->llama_ctx) llama_free(shc->llama_ctx);
    if (shc->llama_model) {
        llama_model_free(shc->llama_model);
        llama_backend_free();
    }

    pthread_rwlock_destroy(&shc->lock);
    free(shc);
}

// ─── SOCKET SERVER ─────────────────────────────────────────────
static void *client_thread(void *arg) {
    int fd = *(int*)arg;
    free(arg);

    // Get global context (simplified - in production use proper context passing)
    extern silicon_hc_t *g_shc;
    silicon_hc_t *shc = g_shc;

    char buf[4096];
    ssize_t n;

    while ((n = read(fd, buf, sizeof(buf)-1)) > 0) {
        buf[n] = '\0';

        if (strncmp(buf, "BURN:", 5) == 0) {
            shc_burn(shc, buf + 5);
            write(fd, "BURNED\n", 7);

        } else if (strncmp(buf, "RECALL:", 7) == 0) {
            char *result = shc_recall(shc, buf + 7);
            char resp[2048];
            snprintf(resp, sizeof(resp), "RECALL:%s\n", result);
            write(fd, resp, strlen(resp));

        } else if (strncmp(buf, "EMOTION:", 8) == 0) {
            float j, f, s, d;
            sscanf(buf + 8, "%f,%f,%f,%f", &j, &f, &s, &d);
            shc_set_emotion(shc, j, f, s, d);
            write(fd, "EMOTION_SET\n", 12);

        } else if (strncmp(buf, "AROUSAL:", 8) == 0) {
            float a;
            sscanf(buf + 8, "%f", &a);
            shc_set_arousal(shc, a);
            write(fd, "AROUSAL_SET\n", 13);

        } else if (strncmp(buf, "GOAL:", 5) == 0) {
            shc_pfc_direct(shc, buf + 5);
            write(fd, "GOAL_SET\n", 10);

        } else if (strncmp(buf, "CONSOLIDATE", 11) == 0) {
            shc_consolidate(shc);
            write(fd, "CONSOLIDATED\n", 14);

        } else if (strncmp(buf, "STATUS", 6) == 0) {
            char resp[1024];
            snprintf(resp, sizeof(resp), 
                "MEMORIES:%u\nCONSCIOUSNESS:%.3f\nAROUSAL:%.3f\nREM:%s\n",
                shc->memory_count,
                shc->brain.reticular.consciousness,
                shc->brain.chemistry.norepinephrine,
                shc->brain.reticular.REM_mode ? "YES" : "NO");
            write(fd, resp, strlen(resp));

        } else {
            write(fd, "UNKNOWN\n", 8);
        }
    }

    close(fd);
    return NULL;
}

silicon_hc_t *g_shc = NULL;

static void run_server(silicon_hc_t *shc) {
    g_shc = shc;  // Global for thread access

    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    memset(addr.sun_path, 0, sizeof(addr.sun_path));
    {
        size_t n = strlen(sock_path);
        if (n >= sizeof(addr.sun_path)) n = sizeof(addr.sun_path) - 1;
        memcpy(addr.sun_path, sock_path, n);
    }

    unlink(sock_path);
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }
    listen(sock, 16);
    chmod(sock_path, 0666);

    printf("[+] Listening on %s\n", sock_path);

    while (1) {
        int *client = malloc(sizeof(int));
        *client = accept(sock, NULL, NULL);
        pthread_t tid;
        pthread_create(&tid, NULL, client_thread, client);
        pthread_detach(tid);
    }
}

// ─── MAIN ───────────────────────────────────────────────────────
int main(int argc, char **argv) {
    printf("╔══════════════════════════════════════════════════════╗\n");
    printf("║   SILICON HIPPOCAMPUS v3.0                           ║\n");
    printf("║   Clifford Algebra | Full Brain | Vulkan | llama.cpp ║\n");
    printf("╚══════════════════════════════════════════════════════╝\n");

    load_runtime_config();
    const char *model = (argc > 1) ? argv[1] : "/opt/silicon-hc/models/dolphin-llama3.Q4_K_M.gguf";
    bool use_gpu = (argc > 2 && strcmp(argv[2], "--cpu") != 0);

    silicon_hc_t *shc = shc_create(model, use_gpu);

    // Daemonize if requested
    if (argc > 2 && strcmp(argv[2], "-d") == 0) {
        daemon(0, 0);
    }

    run_server(shc);

    shc_destroy(shc);
    return 0;
}
