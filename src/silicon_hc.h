// silicon_hc.h
// Silicon Hippocampus v3.0 - Full Neuro-Symbolic Architecture
// Clifford Algebra + Extended Brain Regions
// Arch Linux | Vulkan | llama.cpp

#ifndef SILICON_HC_H
#define SILICON_HC_H

#define _GNU_SOURCE
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <vulkan/vulkan.h>
#include <pthread.h>
#include "clifford.h"

// ─── DIMENSIONS ──────────────────────────────────────────────────
#define INPUT_DIM       64
#define HIDDEN_DIM      640
#define EXPANSION       10
#define CLIFFORD_DIM    8       // 3D GA: 1 + 3 + 3 + 1 = 8 multivector components
#define MAX_MEMORIES    65536
#define MAX_ACTIVE      16      // Thalamus gating limit
#define EMOTION_DIM     4       // Joy, Fear, Surprise, Disgust

// ─── CLIFFORD ALGEBRA ────────────────────────────────────────────
typedef struct {
    multivector_t data[INPUT_DIM / CLIFFORD_DIM];  // 8 multivectors = 64 floats
} clifford_input_t;

// ─── BRAIN REGION STATES ───────────────────────────────────────
typedef struct {
    float activation;           // 0.0 - 1.0
    float dopamine;             // Reward signal
    float norepinephrine;       // Arousal
    float serotonin;            // Mood stability
    float gaba;                 // Inhibition
} neurochemical_t;

typedef struct {
    // Prefrontal Cortex - Executive Control
    struct {
        float working_memory[INPUT_DIM];
        float goal_vector[INPUT_DIM];
        float inhibition;       // Stop-signal
        uint32_t focus_token;
        bool store_decision;
    } pfc;

    // Amygdala - Emotional Weighting
    struct {
        float emotional_tag[EMOTION_DIM];
        float threat_level;
        float reward_prediction;
        float salience;         // Attention grab
    } amygdala;

    // Thalamus - Sensory Gating
    struct {
        float gate_weights[MAX_ACTIVE];
        uint32_t active_indices[MAX_ACTIVE];
        uint32_t active_count;
        float arousal_threshold;
    } thalamus;

    // Cerebellum - Error Correction / Prediction
    struct {
        float predicted_next[INPUT_DIM];
        float error_signal[INPUT_DIM];
        float learning_rate;
        uint32_t tick;          // Timing oscillator
    } cerebellum;

    // Reticular Formation - Consciousness Level
    struct {
        float consciousness;    // 0 = coma, 1 = hyper-aware
        float sleep_pressure;
        float circadian_phase;  // 0-2π
        bool REM_mode;
    } reticular;

    // Hippocampus Proper (DG + CA3 + CA1)
    struct {
        float dg_matrix[HIDDEN_DIM][INPUT_DIM];     // Dentate Gyrus
        float ca3_weights[HIDDEN_DIM][HIDDEN_DIM];  // Associative
        float ca1_projector[INPUT_DIM][HIDDEN_DIM]; // Output
        float state[HIDDEN_DIM];
        float theta_phase;      // 4-12 Hz oscillation
    } hippocampus;

    // Global Neurochemistry
    neurochemical_t chemistry;

} brain_state_t;

// ─── MEMORY SLOT ────────────────────────────────────────────────
typedef struct {
    union {
        float vector[INPUT_DIM];
        clifford_input_t clifford;
    } encoding;

    char text[1024];
    uint64_t timestamp;
    uint32_t access_count;

    // Emotional & Contextual Metadata
    float emotional_valence[EMOTION_DIM];
    float pfc_goal_alignment;
    uint32_t consolidation_level;  // 0=fragile, 10=crystallized

    // Clifford Rotor (orientation in conceptual space)
    multivector_t orientation;

} memory_slot_t;

// ─── VULKAN BUFFERS ─────────────────────────────────────────────
typedef struct {
    VkBuffer buf_input;
    VkBuffer buf_dg;
    VkBuffer buf_core;
    VkBuffer buf_state;
    VkBuffer buf_next;
    VkBuffer buf_clifford;      // Multivector operations
    VkBuffer buf_emotion;       // Amygdala weights
    VkBuffer buf_pfc;           // Executive control

    VkDeviceMemory mem_input;
    VkDeviceMemory mem_dg;
    VkDeviceMemory mem_core;
    VkDeviceMemory mem_state;
    VkDeviceMemory mem_next;
    VkDeviceMemory mem_clifford;
    VkDeviceMemory mem_emotion;
    VkDeviceMemory mem_pfc;

    void *ptr_input;
    void *ptr_state;
    void *ptr_clifford;
    void *ptr_emotion;
    void *ptr_pfc;
} gpu_buffers_t;

// ─── PIPELINES ──────────────────────────────────────────────────
typedef struct {
    VkPipeline dg_project;
    VkPipeline hebbian_update;
    VkPipeline recall_iter;
    VkPipeline clifford_rotor;      // Geometric rotation
    VkPipeline clifford_wedge;      // Outer product (grade expansion)
    VkPipeline emotional_weight;    // Amygdala modulation
    VkPipeline thalamic_gate;       // Attention filtering
    VkPipeline pfc_inhibit;         // Executive suppression

    VkPipelineLayout layout_dg;
    VkPipelineLayout layout_hebb;
    VkPipelineLayout layout_recall;
    VkPipelineLayout layout_clifford;
    VkPipelineLayout layout_emotion;
    VkPipelineLayout layout_thalamus;
    VkPipelineLayout layout_pfc;
} gpu_pipelines_t;

// ─── MAIN CONTEXT ───────────────────────────────────────────────
typedef struct {
    // Vulkan
    VkInstance instance;
    VkDevice device;
    VkQueue queue;
    VkCommandPool cmd_pool;
    VkDescriptorPool desc_pool;
    VkPhysicalDevice physical;
    uint32_t queue_family;

    gpu_buffers_t gpu;
    gpu_pipelines_t pipes;

    // Brain State
    brain_state_t brain;
    memory_slot_t memories[MAX_MEMORIES];
    uint32_t memory_count;

    // llama.cpp
    struct llama_model *llama_model;
    struct llama_context *llama_ctx;

    // Threading
    pthread_rwlock_t lock;

    // Configuration
    bool use_clifford;
    bool use_emotion;
    bool use_pfc;
    bool use_thalamus;
    bool use_cerebellum;
    bool REM_sleep;         // Offline consolidation

} silicon_hc_t;

// ─── API ────────────────────────────────────────────────────────
silicon_hc_t* shc_create(const char *model_path, bool use_gpu);
void shc_destroy(silicon_hc_t *shc);

// Core Operations
void shc_burn(silicon_hc_t *shc, const char *text);
char* shc_recall(silicon_hc_t *shc, const char *cue);
void shc_consolidate(silicon_hc_t *shc);  // Sleep/REM cycle

// Clifford Operations
void shc_clifford_rotate(silicon_hc_t *shc, multivector_t *mv, float angle, int plane);
float shc_clifford_similarity(const multivector_t *a, const multivector_t *b);

// Brain Region Control
void shc_set_arousal(silicon_hc_t *shc, float level);
void shc_set_emotion(silicon_hc_t *shc, float joy, float fear, float surprise, float disgust);
void shc_pfc_direct(silicon_hc_t *shc, const char *goal);
void shc_thalamus_gate(silicon_hc_t *shc, float threshold);

/* Age is unsigned. Negating it wraps and expf overflows to +inf. */
static inline float shc_recency_bonus(uint64_t timestamp, uint64_t now) {
    double age = 0.0;
    if (now >= timestamp) age = (double)(now - timestamp);
    return expf((float)(-age / 86400.0)) * 0.1f;
}

// Persistence
void shc_save_state(silicon_hc_t *shc, const char *path);
void shc_load_state(silicon_hc_t *shc, const char *path);

#endif
