/* rdr_vulkan.c: the renderer interface (render/rdr.h) on Vulkan, for Linux, the Steam
 * Deck and Android.
 *
 * A picture is drawn 4 samples to a pixel, with a depth buffer, at the window's own
 * pixels, and resolved straight into the swapchain's image: nothing is scaled, whatever
 * the window's shape. One that is to be read back (keep), or that no window takes, is
 * resolved into an image of its own first. The colour combiner, the tiles' wrap, mirror
 * and mask rules and the alpha compare run in the fragment shader (shaders/draw.frag)
 * from each draw's state; the blender's modes are fixed-function blends.
 *
 * Presents are first in, first out, at each of the display's refreshes: rdr_frame_wait is
 * held by the swapchain until it has an image to give, so that the pictures keep the
 * display's own time, 60, 144 or 240 Hz, and none is torn. Where the driver can tell when
 * a picture has been shown (VK_KHR_present_wait), no more than one waits behind it.
 *
 * Plain Vulkan 1.0 but for that. Draws that follow one another with the same state are one
 * (rdr_batch.h). A draw's state goes through a dynamic uniform buffer, its vertices and
 * the textures' pixels through rings. Each texture has a descriptor set of its own, made
 * with it: a draw binds two. Depth test, depth write and blend are pipeline state: every
 * combination is made at the start, on a thread of its own, or when it is first drawn
 * with, if that is sooner. Two pictures are in the making at a time, each with its command
 * buffers and rings; a texture freed while one may still read it is destroyed once that
 * has finished. A ring that is full is replaced by one of twice the size: a picture is
 * never cut short.
 *
 * Textures lie in blocks of equal slots, so that making one allocates no memory. Each
 * one's pixels are kept, for a graphics card that is lost (a reset after a hang): all is
 * then made again, and the game goes on.
 *
 * The shaders are in rdr_vk_spv.h as SPIR-V: after a change to one in shaders/, run
 * shaders/build.sh (it needs glslangValidator) and keep what it writes. */
#include <vulkan/vulkan.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../rdr.h"
#include "../rdr_batch.h"
#include "host.h"
#include "rdr_vk_spv.h"

extern volatile int dkr_frames_shown;                 /* os/thread.c (DKR_STATS) */

/* ---- the draw's state: shaders/draw_u.glsl, std140 -------------------------------------- */
typedef struct TileU { float org[4]; int32_t size[4], wrap[4], cl[4]; } TileU;
typedef struct U {
    int32_t cc[4][4];
    float prim[4], env[4], fog[4], blendc[4];
    float plod, scale;                                /* scale: target pixels to one of the picture's */
    int32_t cycle, filter, fog_blend, alpha_cmp, ntex, balpha, seed, pad;
    float fb[2];
    TileU tile[RDR_NTEX];
    float fog_at[4];                                  /* from, step, 1: by distance */
    float fog_share[RDR_FOG_SHARES];
} U;
_Static_assert(offsetof(U, prim) == 64 && offsetof(U, plod) == 128 && offsetof(U, fb) == 168 &&
               offsetof(U, tile) == 176 && offsetof(U, fog_at) == 304 && sizeof(U) == 448, "U must match draw_u.glsl");

#define SAMPLES    VK_SAMPLE_COUNT_4_BIT              /* multisampling: the console's edge coverage */
#define TEXFMT     VK_FORMAT_R8G8B8A8_UNORM
#define NTEX       RDR_NTEX
#define FRAMES     2                                  /* in the making */
#define VTX_RING   (4u << 20)                         /* the rings' first sizes */
#define UBO_RING   (1u << 20)
#define TEX_RING   (4u << 20)
#define UBO_SETS   64                                 /* (a set for each uniform ring there ever is) */
#define POOL_SETS  1024                               /* the texture sets of one descriptor pool */
#define SHOW_NS    100000000ull                       /* the longest the display is waited for */
#define BLOCK      (4u << 20)                         /* textures' memory is taken in these, */
#define CLASS0     10                                 /* in slots of 1 KB (2^10) to 1 MB (2^20) */
#define NCLASS     11

typedef struct vtex {
    VkImage image;
    VkImageView view;
    VkDeviceMemory own;                               /* memory of its own, one too large for a slot */
    int cls;                                          /* its slot's class and place, or -1 */
    uint32_t slot;
    VkDescriptorSet set;                              /* it alone, as a draw binds it */
    int w, h;
    uint8_t *rgba;                                    /* its pixels, kept */
} vtex;
typedef struct ring {
    VkBuffer buf;
    VkDeviceMemory mem;
    uint8_t *map;
    VkDeviceSize size, used;
    VkBufferUsageFlags usage;
} ring;

/* what one picture in the making holds */
typedef struct vframe {
    VkCommandBuffer cmd, upcmd;                       /* its drawing, its texture uploads */
    VkFence fence;
    VkSemaphore acquire;
    int submitted;                                    /* the fence is to be waited for */
    ring ubo, vtx, stage;
    VkDescriptorSet set_ubo;
    vtex *dead;                                       /* textures freed and rings outgrown: */
    int ndead, capdead;                               /* destroyed once it has finished */
    ring *old;
    int nold, capold;
} vframe;

typedef struct tpool { VkDeviceMemory *mem; int nmem, capmem; uint32_t *free; int nfree, capfree; } tpool;

static VkInstance       s_inst;
static VkPhysicalDevice s_phys;
static VkDevice         s_dev;
static VkQueue          s_queue;
static uint32_t         s_qfam;
static VkPhysicalDeviceMemoryProperties s_memprops;
static VkDeviceSize     s_ubo_align;
static int              s_depth_clamp;
static int              s_lost;                       /* the device is gone: to be made again */
static int              s_presents;                   /* it was made for a window */
static PFN_vkWaitForPresentKHR p_wait_present;        /* NULL: the driver has none */

static VkCommandPool    s_pool;
static vframe           s_f[FRAMES];
static vframe          *s_fr = s_f;                   /* the one being filled, or filled last */
static int              s_open;                       /* s_fr is being filled: waited for, emptied */
static int              s_drawing;                    /* its pass is being recorded */
static int              s_up_rec;                     /* s_fr->upcmd is being recorded */

/* the targets: s_ms (multisampled colour) and s_dep, resolved into the swapchain's image or
 * into s_color */
static VkImage          s_ms, s_dep, s_color;
static VkDeviceMemory   s_ms_mem, s_dep_mem, s_color_mem;
static VkImageView      s_ms_view, s_dep_view, s_color_view;
static VkFormat         s_fmt, s_dep_fmt;
static VkColorSpaceKHR  s_space;
static VkRenderPass     s_pass[2];                    /* into the window / into s_color */
static VkFramebuffer    s_color_fb;
static int              s_tw, s_th;                   /* the targets' size */
static float            s_fb_w, s_fb_h;               /* the picture's size, in the game's pixels */
static float            s_sx = 1, s_sy = 1;           /* target pixels to one of those: across, down */

static VkDescriptorSetLayout s_lay_ubo, s_lay_tex;
static VkPipelineLayout s_playout;
static VkDescriptorPool s_pool_ubo;
static VkDescriptorPool *s_pools;                     /* the textures' sets', the last being filled */
static int              s_npools, s_cappools, s_pool_left;   /* and the sets still free in that one */
static VkDescriptorSet *s_sets;                       /* sets of textures gone, for others */
static int              s_nsets, s_capsets;
static VkSampler        s_nearest;
static VkShaderModule   s_vs, s_fs;
static VkPipelineCache  s_pcache;
static VkPipeline       s_pipes[RDR_MODES];           /* by rdr_mode; read and written atomically */
static int              s_warming;                    /* the thread that makes them is at work */

static vtex            *s_tex;                        /* handle -> texture; [0]: the empty 1x1 */
static int              s_ntex, s_captex;
static tpool            s_blocks[NCLASS];

static void            *s_window;                     /* the host's window (rdr_window) */
static VkSurfaceKHR     s_surface;
static VkSwapchainKHR   s_swap;
static VkImage         *s_swap_img;
static VkImageView     *s_swap_view;
static VkFramebuffer   *s_swap_fb;                    /* with the targets; made when first drawn to */
static VkSemaphore     *s_sem_done;                   /* one per image, as a present may still hold it */
static uint32_t         s_nswap;
static int              s_swap_w, s_swap_h;
static int              s_win_w, s_win_h;             /* the window's pixels when it was made */
static int              s_swap_copy;                  /* its images can be copied to */
static int              s_stale;                      /* it is to be made again */
static int              s_age;                        /* pictures it has shown */
static int              s_img = -1;                   /* the image to draw into, or -1 */
static uint64_t         s_shown;                      /* the last picture's number to the display */

static uint32_t         s_frames;                     /* the noise's seed */
static int              s_keep;                       /* this picture is to be read back */
static vframe          *s_kept;                       /* the picture that can be, or NULL */
static ring             s_read;                       /* where it is copied to */
static int              s_read_w, s_read_h;
static uint32_t        *s_pixels;
static size_t           s_npixels;

static int vk_check(VkResult r, const char *what)
{
    if (r == VK_ERROR_DEVICE_LOST)
        s_lost = 1;
    if (r != VK_SUCCESS)
        fprintf(stderr, "rdr_vulkan: %s: %d\n", what, (int)r);
    return r == VK_SUCCESS;
}
#define VK_OK(x) vk_check((x), #x)

/* p, holding cap things of size, made to hold n */
static void *room(void *p, int *cap, int n, size_t size)
{
    int c = *cap ? *cap : 16;
    if (n <= *cap)
        return p;
    while (c < n)
        c *= 2;
    p = realloc(p, size * (size_t)c);
    if (!p) {
        fprintf(stderr, "rdr_vulkan: out of memory\n");
        abort();
    }
    *cap = c;
    return p;
}

/* the host's window, on the main thread when it opens; the surface is made
 * from it when the renderer starts */
void rdr_window(void)
{
    s_window = host_window_handle();
}

/* another picture of the swapchain's would be better made anew. Not on Android: there every one is called
 * so while the phone is turned, and a new one is no better (the system turns the picture) */
static int could_be_better(VkResult r)
{
#ifdef __ANDROID__
    (void)r;
    return 0;
#else
    /* (some displays call every swapchain less than the best: not one after another) */
    return r == VK_SUBOPTIMAL_KHR && s_age > 60;
#endif
}

/* ---- memory ---------------------------------------------------------------------------- */
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    uint32_t i;
    for (i = 0; i < s_memprops.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (s_memprops.memoryTypes[i].propertyFlags & want) == want)
            return i;
    return UINT32_MAX;
}

static int mem_take(VkDeviceSize size, uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags least,
                    VkDeviceMemory *mem)
{
    VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
    ai.allocationSize = size;
    ai.memoryTypeIndex = mem_type(bits, want);
    if (ai.memoryTypeIndex == UINT32_MAX)
        ai.memoryTypeIndex = mem_type(bits, least);
    return ai.memoryTypeIndex != UINT32_MAX && VK_OK(vkAllocateMemory(s_dev, &ai, NULL, mem));
}

static void ring_destroy(ring *r)
{
    if (r->buf)
        vkDestroyBuffer(s_dev, r->buf, NULL);
    if (r->mem)
        vkFreeMemory(s_dev, r->mem, NULL);
    memset(r, 0, sizeof *r);
}

/* a buffer the processor writes to as it goes along (or reads, for a picture read back) */
static int ring_make(ring *r, VkDeviceSize size, VkBufferUsageFlags usage)
{
    const VkMemoryPropertyFlags see = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const VkMemoryPropertyFlags best = usage == VK_BUFFER_USAGE_TRANSFER_DST_BIT ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0;
    VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    VkMemoryRequirements rq;
    void *m = NULL;
    memset(r, 0, sizeof *r);
    bi.size = size;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!VK_OK(vkCreateBuffer(s_dev, &bi, NULL, &r->buf)))
        return 0;
    vkGetBufferMemoryRequirements(s_dev, r->buf, &rq);
    if (!mem_take(rq.size, rq.memoryTypeBits, see | best, see, &r->mem) ||
        !VK_OK(vkBindBufferMemory(s_dev, r->buf, r->mem, 0)) ||
        !VK_OK(vkMapMemory(s_dev, r->mem, 0, VK_WHOLE_SIZE, 0, &m))) {
        ring_destroy(r);
        return 0;
    }
    r->map = (uint8_t *)m;
    r->size = size;
    r->usage = usage;
    return 1;
}

/* Room for n bytes in one of this picture's rings: the offset, or -1 when there is no
 * memory for it. A full ring is put away until the picture has finished, for one of twice
 * its size: *anew is set then (what was bound of it is to be bound again). */
static int64_t ring_take(ring *r, VkDeviceSize n, VkDeviceSize align, int *anew)
{
    VkDeviceSize o = (r->used + align - 1) / align * align;
    if (o + n > r->size) {
        vframe *f = s_fr;
        VkDeviceSize size = r->size * 2;
        ring big;
        while (size < n)
            size *= 2;
        if (!ring_make(&big, size, r->usage))
            return -1;
        f->old = (ring *)room(f->old, &f->capold, f->nold + 1, sizeof *f->old);
        f->old[f->nold++] = *r;
        *r = big;
        *anew = 1;
        o = 0;
    }
    r->used = o + n;
    return (int64_t)o;
}

static void barrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkAccessFlags src_acc,
                    VkAccessFlags dst_acc, VkPipelineStageFlags src_st, VkPipelineStageFlags dst_st)
{
    VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
    b.oldLayout = from;
    b.newLayout = to;
    b.srcAccessMask = src_acc;
    b.dstAccessMask = dst_acc;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img;
    b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b.subresourceRange.levelCount = 1;
    b.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(c, src_st, dst_st, 0, 0, NULL, 0, NULL, 1, &b);
}

static VkImageView make_view(VkImage img, VkFormat fmt, VkImageAspectFlags aspect)
{
    VkImageViewCreateInfo vi = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
    VkImageView v = VK_NULL_HANDLE;
    vi.image = img;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = fmt;
    vi.subresourceRange.aspectMask = aspect;
    vi.subresourceRange.levelCount = 1;
    vi.subresourceRange.layerCount = 1;
    return VK_OK(vkCreateImageView(s_dev, &vi, NULL, &v)) ? v : VK_NULL_HANDLE;
}

static int make_image(int w, int h, VkFormat fmt, VkSampleCountFlagBits samples, VkImageUsageFlags usage, VkImage *img)
{
    VkImageCreateInfo ii = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = fmt;
    ii.extent.width = (uint32_t)w;
    ii.extent.height = (uint32_t)h;
    ii.extent.depth = 1;
    ii.mipLevels = 1;
    ii.arrayLayers = 1;
    ii.samples = samples;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = usage;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    *img = VK_NULL_HANDLE;
    return VK_OK(vkCreateImage(s_dev, &ii, NULL, img));
}

/* ---- textures -------------------------------------------------------------------------- */
/* a slot of 1 << (CLASS0 + c) bytes in one of the class's blocks */
static int slot_take(int c, uint32_t bits, uint32_t *slot)
{
    tpool *p = &s_blocks[c];
    if (!p->nfree) {
        int n = (int)(BLOCK >> (CLASS0 + c)), i;
        VkDeviceMemory m;
        if (!mem_take(BLOCK, bits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, &m))
            return 0;
        p->mem = (VkDeviceMemory *)room(p->mem, &p->capmem, p->nmem + 1, sizeof *p->mem);
        p->free = (uint32_t *)room(p->free, &p->capfree, (p->nmem + 1) * n, sizeof *p->free);
        for (i = n - 1; i >= 0; i--)
            p->free[p->nfree++] = (uint32_t)p->nmem << 16 | (uint32_t)i;
        p->mem[p->nmem++] = m;
    }
    *slot = p->free[--p->nfree];
    return 1;
}

/* a set for a texture */
static VkDescriptorSet set_take(void)
{
    VkDescriptorSetAllocateInfo da = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (s_nsets)
        return s_sets[--s_nsets];
    if (!s_pool_left) {
        VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, POOL_SETS };
        VkDescriptorPoolCreateInfo pi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
        VkDescriptorPool p;
        pi.maxSets = POOL_SETS;
        pi.poolSizeCount = 1;
        pi.pPoolSizes = &ps;
        if (!VK_OK(vkCreateDescriptorPool(s_dev, &pi, NULL, &p)))
            return VK_NULL_HANDLE;
        s_pools = (VkDescriptorPool *)room(s_pools, &s_cappools, s_npools + 1, sizeof *s_pools);
        s_pools[s_npools++] = p;
        s_pool_left = POOL_SETS;
    }
    da.descriptorPool = s_pools[s_npools - 1];
    da.descriptorSetCount = 1;
    da.pSetLayouts = &s_lay_tex;
    if (!VK_OK(vkAllocateDescriptorSets(s_dev, &da, &set)))
        return VK_NULL_HANDLE;
    s_pool_left--;
    return set;
}

static int tex_set(vtex *t)
{
    VkDescriptorImageInfo di = { s_nearest, t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkWriteDescriptorSet wr = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
    if (!(t->set = set_take()))
        return 0;
    wr.dstSet = t->set;
    wr.descriptorCount = 1;
    wr.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    wr.pImageInfo = &di;
    vkUpdateDescriptorSets(s_dev, 1, &wr, 0, NULL);
    return 1;
}

/* what the card holds of a texture, let go; its pixels stay */
static void tex_destroy(vtex *t)
{
    if (t->view)
        vkDestroyImageView(s_dev, t->view, NULL);
    if (t->image)
        vkDestroyImage(s_dev, t->image, NULL);
    if (t->own)
        vkFreeMemory(s_dev, t->own, NULL);
    if (t->cls >= 0)
        s_blocks[t->cls].free[s_blocks[t->cls].nfree++] = t->slot;
    if (t->set) {
        s_sets = (VkDescriptorSet *)room(s_sets, &s_capsets, s_nsets + 1, sizeof *s_sets);
        s_sets[s_nsets++] = t->set;
    }
    t->set = VK_NULL_HANDLE;
    t->view = VK_NULL_HANDLE;
    t->image = VK_NULL_HANDLE;
    t->own = VK_NULL_HANDLE;
    t->cls = -1;
}

static int tex_memory(vtex *t)
{
    VkMemoryRequirements rq;
    int c;
    vkGetImageMemoryRequirements(s_dev, t->image, &rq);
    for (c = 0; c < NCLASS; c++)
        if (rq.size <= 1u << (CLASS0 + c) && rq.alignment <= 1u << (CLASS0 + c))
            break;
    if (c < NCLASS) {
        if (!slot_take(c, rq.memoryTypeBits, &t->slot))
            return 0;
        t->cls = c;
        return VK_OK(vkBindImageMemory(s_dev, t->image, s_blocks[c].mem[t->slot >> 16],
                                       (VkDeviceSize)(t->slot & 0xFFFF) << (CLASS0 + c)));
    }
    return mem_take(rq.size, rq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, &t->own) &&
           VK_OK(vkBindImageMemory(s_dev, t->image, t->own, 0));
}

static void frame_open(void);

/* The uploads are recorded into a command buffer of their own, submitted with the
 * picture, ahead of its drawing (rdr_frame_end). */
static VkCommandBuffer up_begin(void)
{
    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    if (s_up_rec)
        return s_fr->upcmd;
    frame_open();
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(s_fr->upcmd, &bi);
    s_up_rec = 1;
    return s_fr->upcmd;
}

/* t's image from its pixels (rgba, w and h) */
static int tex_make(vtex *t)
{
    size_t n = (size_t)t->w * (size_t)t->h * 4;
    VkBufferImageCopy cp;
    VkCommandBuffer c;
    int64_t o;
    int anew = 0;
    t->cls = -1;
    c = up_begin();
    if (!make_image(t->w, t->h, TEXFMT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                    &t->image) ||
        !tex_memory(t) || !(t->view = make_view(t->image, TEXFMT, VK_IMAGE_ASPECT_COLOR_BIT)) ||
        !tex_set(t) || (o = ring_take(&s_fr->stage, n, 256, &anew)) < 0) {
        tex_destroy(t);
        return 0;
    }
    memcpy(s_fr->stage.map + o, t->rgba, n);
    barrier(c, t->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    memset(&cp, 0, sizeof cp);
    cp.bufferOffset = (VkDeviceSize)o;
    cp.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    cp.imageSubresource.layerCount = 1;
    cp.imageExtent.width = (uint32_t)t->w;
    cp.imageExtent.height = (uint32_t)t->h;
    cp.imageExtent.depth = 1;
    vkCmdCopyBufferToImage(c, s_fr->stage.buf, t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
    barrier(c, t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    return 1;
}

int rdr_texture(const uint8_t *rgba, int w, int h)
{
    size_t n = (size_t)w * (size_t)h * 4;
    vtex *t;
    int i;
    if (!s_ntex || w <= 0 || h <= 0)
        return 0;
    for (i = 1; i < s_ntex; i++)
        if (!s_tex[i].rgba)
            break;
    if (i == s_ntex) {
        s_tex = (vtex *)room(s_tex, &s_captex, s_ntex + 1, sizeof *s_tex);
        s_ntex++;
    }
    t = &s_tex[i];
    memset(t, 0, sizeof *t);
    t->cls = -1;
    if (!(t->rgba = (uint8_t *)malloc(n)))
        return 0;
    memcpy(t->rgba, rgba, n);
    t->w = w;
    t->h = h;
    /* (one that cannot be made on a lost card is made with the others on the next) */
    if (!s_lost && !tex_make(t) && !s_lost) {
        free(t->rgba);
        t->rgba = NULL;
        return 0;
    }
    return i;
}

static void flush(void);
static struct bound {                                 /* what the picture's command buffer has bound */
    VkPipeline pipe;
    int tex[NTEX], sets;                              /* the textures' sets, once there are any */
    int64_t uo;                                       /* the uniforms bound, -1: none */
    int sc[4], vtx;
    U u;                                              /* those last written to the ring */
    int64_t ulast;                                    /* at this offset, -1: none yet */
} s_bound;

void rdr_texture_free(int tex)
{
    vframe *f;
    if (tex <= 0 || tex >= s_ntex || !s_tex[tex].rgba)
        return;
    flush();                                          /* its handle may be another texture's next */
    s_bound.sets = 0;
    free(s_tex[tex].rgba);
    s_tex[tex].rgba = NULL;
    if (s_tex[tex].image) {
        f = s_fr;                                     /* this picture, or the last, may still read it */
        f->dead = (vtex *)room(f->dead, &f->capdead, f->ndead + 1, sizeof *f->dead);
        f->dead[f->ndead++] = s_tex[tex];
    }
    memset(&s_tex[tex], 0, sizeof s_tex[tex]);
    s_tex[tex].cls = -1;
}

/* a finished picture's freed textures and outgrown rings */
static void reap(vframe *f)
{
    int i;
    for (i = 0; i < f->ndead; i++)
        tex_destroy(&f->dead[i]);
    for (i = 0; i < f->nold; i++)
        ring_destroy(&f->old[i]);
    f->ndead = f->nold = 0;
}

/* a new uniform ring's set */
static int ubo_set(vframe *f)
{
    VkDescriptorSetAllocateInfo da = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
    VkDescriptorBufferInfo bi;
    VkWriteDescriptorSet wr = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
    da.descriptorPool = s_pool_ubo;
    da.descriptorSetCount = 1;
    da.pSetLayouts = &s_lay_ubo;
    if (!VK_OK(vkAllocateDescriptorSets(s_dev, &da, &f->set_ubo)))
        return 0;
    bi.buffer = f->ubo.buf;
    bi.offset = 0;
    bi.range = sizeof(U);
    wr.dstSet = f->set_ubo;
    wr.descriptorCount = 1;
    wr.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
    wr.pBufferInfo = &bi;
    vkUpdateDescriptorSets(s_dev, 1, &wr, 0, NULL);
    return 1;
}

/* ---- targets ------------------------------------------------------------------------------ */
static void image_destroy(VkImage *img, VkDeviceMemory *mem, VkImageView *view)
{
    if (*view)
        vkDestroyImageView(s_dev, *view, NULL);
    if (*img)
        vkDestroyImage(s_dev, *img, NULL);
    if (*mem)
        vkFreeMemory(s_dev, *mem, NULL);
    *view = VK_NULL_HANDLE;
    *img = VK_NULL_HANDLE;
    *mem = VK_NULL_HANDLE;
}

static void targets_destroy(void)
{
    uint32_t i;
    if (s_tw)
        vkDeviceWaitIdle(s_dev);
    for (i = 0; i < s_nswap; i++)
        if (s_swap_fb[i]) {
            vkDestroyFramebuffer(s_dev, s_swap_fb[i], NULL);
            s_swap_fb[i] = VK_NULL_HANDLE;
        }
    if (s_color_fb)
        vkDestroyFramebuffer(s_dev, s_color_fb, NULL);
    s_color_fb = VK_NULL_HANDLE;
    image_destroy(&s_ms, &s_ms_mem, &s_ms_view);
    image_destroy(&s_dep, &s_dep_mem, &s_dep_view);
    image_destroy(&s_color, &s_color_mem, &s_color_view);
    s_tw = s_th = 0;
}

static int target(int w, int h, VkFormat fmt, VkSampleCountFlagBits samples, VkImageUsageFlags usage,
                  VkImageAspectFlags aspect, VkMemoryPropertyFlags where, VkImage *img, VkDeviceMemory *mem, VkImageView *view)
{
    VkMemoryRequirements rq;
    if (!make_image(w, h, fmt, samples, usage, img))
        return 0;
    vkGetImageMemoryRequirements(s_dev, *img, &rq);
    return mem_take(rq.size, rq.memoryTypeBits, where, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, mem) &&
           VK_OK(vkBindImageMemory(s_dev, *img, *mem, 0)) && (*view = make_view(*img, fmt, aspect)) != VK_NULL_HANDLE;
}

static int targets_make(int w, int h)
{
    /* (what lives only while a pass lasts needs no memory on a card that draws in tiles) */
    const VkMemoryPropertyFlags lazy = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT;
    const VkImageUsageFlags pass_only = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    targets_destroy();
    if (!target(w, h, s_fmt, SAMPLES, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | pass_only, VK_IMAGE_ASPECT_COLOR_BIT, lazy, &s_ms,
                &s_ms_mem, &s_ms_view) ||
        !target(w, h, s_dep_fmt, SAMPLES, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | pass_only, VK_IMAGE_ASPECT_DEPTH_BIT,
                lazy, &s_dep, &s_dep_mem, &s_dep_view)) {
        targets_destroy();
        return 0;
    }
    s_tw = w;
    s_th = h;
    return 1;
}

static VkFramebuffer make_fb(VkRenderPass pass, VkImageView into)
{
    VkFramebufferCreateInfo fi = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
    VkFramebuffer fb = VK_NULL_HANDLE;
    VkImageView at[3];
    at[0] = s_ms_view;
    at[1] = s_dep_view;
    at[2] = into;
    fi.renderPass = pass;
    fi.attachmentCount = 3;
    fi.pAttachments = at;
    fi.width = (uint32_t)s_tw;
    fi.height = (uint32_t)s_th;
    fi.layers = 1;
    return VK_OK(vkCreateFramebuffer(s_dev, &fi, NULL, &fb)) ? fb : VK_NULL_HANDLE;
}

/* the picture's framebuffer: the window's image, or s_color */
static VkFramebuffer fb_for(int window)
{
    if (window) {
        if (!s_swap_fb[s_img])
            s_swap_fb[s_img] = make_fb(s_pass[0], s_swap_view[s_img]);
        return s_swap_fb[s_img];
    }
    if (!s_color_fb) {
        image_destroy(&s_color, &s_color_mem, &s_color_view);
        if (target(s_tw, s_th, s_fmt, VK_SAMPLE_COUNT_1_BIT,
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &s_color, &s_color_mem, &s_color_view))
            s_color_fb = make_fb(s_pass[1], s_color_view);
    }
    return s_color_fb;
}

/* The pass a picture is drawn in, all of it: colour and depth cleared, and at its end the
 * samples resolved into the window's image (pass 0, which is ready to present then) or
 * into s_color (pass 1, which is ready to be copied from). */
static int make_passes(void)
{
    VkAttachmentDescription a[3];
    VkAttachmentReference cr = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference dr = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkAttachmentReference rr = { 2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sp;
    VkSubpassDependency dep[2];
    VkRenderPassCreateInfo rp = { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
    int k;
    memset(a, 0, sizeof a);
    for (k = 0; k < 3; k++) {
        a[k].format = k == 1 ? s_dep_fmt : s_fmt;
        a[k].samples = k == 2 ? VK_SAMPLE_COUNT_1_BIT : SAMPLES;
        a[k].loadOp = k == 2 ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR;
        a[k].storeOp = k == 2 ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a[k].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a[k].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a[k].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        a[k].finalLayout = k == 1 ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    memset(&sp, 0, sizeof sp);
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1;
    sp.pColorAttachments = &cr;
    sp.pResolveAttachments = &rr;
    sp.pDepthStencilAttachment = &dr;
    memset(dep, 0, sizeof dep);
    /* after the picture before, which has the same targets, and after the display has given
     * the image (rdr_frame_end waits for that at the colour output) */
    dep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dep[0].dstSubpass = 0;
    dep[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                          VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    dep[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                          VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                           VK_ACCESS_TRANSFER_READ_BIT;
    dep[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep[1].srcSubpass = 0;
    dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    rp.attachmentCount = 3;
    rp.pAttachments = a;
    rp.subpassCount = 1;
    rp.pSubpasses = &sp;
    rp.dependencyCount = 2;
    rp.pDependencies = dep;
    a[2].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    if (!VK_OK(vkCreateRenderPass(s_dev, &rp, NULL, &s_pass[1])))
        return 0;
    if (!s_surface)
        return 1;
    a[2].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    return VK_OK(vkCreateRenderPass(s_dev, &rp, NULL, &s_pass[0]));
}

/* ---- pipelines ----------------------------------------------------------------------------- */
/* rdr_mode's m */
static VkPipeline make_pipe(int m)
{
    const int b = m >> 3, test = m >> 2 & 1, write = m >> 1 & 1, decal = m & 1;
    VkPipelineShaderStageCreateInfo st[2];
    VkVertexInputBindingDescription vb = { 0, sizeof(RdrVtx), VK_VERTEX_INPUT_RATE_VERTEX };
    static const VkVertexInputAttributeDescription va[3] = {
        { 0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(RdrVtx, x) },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(RdrVtx, s) },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(RdrVtx, r) },
    };
    static const VkDynamicState dyn[3] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
                                           VK_DYNAMIC_STATE_DEPTH_BIAS };
    VkPipelineVertexInputStateCreateInfo vi = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
    VkPipelineViewportStateCreateInfo vp = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
    VkPipelineRasterizationStateCreateInfo rs = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
    VkPipelineMultisampleStateCreateInfo ms = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
    VkPipelineDepthStencilStateCreateInfo ds = { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    VkPipelineColorBlendAttachmentState ba;
    VkPipelineColorBlendStateCreateInfo cb = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
    VkPipelineDynamicStateCreateInfo dy = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
    VkGraphicsPipelineCreateInfo pi = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
    VkPipeline p = VK_NULL_HANDLE;

    memset(st, 0, sizeof st);
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = s_vs;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = s_fs;
    st[0].pName = st[1].pName = "main";
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = va;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;                  /* the drawer culls */
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    rs.depthClampEnable = s_depth_clamp ? VK_TRUE : VK_FALSE;   /* (the drawer has clipped) */
    rs.depthBiasEnable = decal ? VK_TRUE : VK_FALSE;  /* (rdr_frame_begin sets how much) */
    ms.rasterizationSamples = SAMPLES;
    ms.alphaToCoverageEnable = b == 4 ? VK_TRUE : VK_FALSE;     /* a texture's edges */
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = write ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = !test ? VK_COMPARE_OP_ALWAYS : decal ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_LESS;
    memset(&ba, 0, sizeof ba);
    ba.colorWriteMask = b == RDR_BLEND_MEM ? 0 : (VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                                  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT);
    if (b == RDR_BLEND_ALPHA || b == RDR_BLEND_ADD) {
        ba.blendEnable = VK_TRUE;
        ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        ba.dstColorBlendFactor = b == RDR_BLEND_ADD ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        ba.colorBlendOp = VK_BLEND_OP_ADD;
        ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;   /* the target's alpha is kept */
        ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        ba.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    cb.attachmentCount = 1;
    cb.pAttachments = &ba;
    dy.dynamicStateCount = 3;
    dy.pDynamicStates = dyn;
    pi.stageCount = 2;
    pi.pStages = st;
    pi.pVertexInputState = &vi;
    pi.pInputAssemblyState = &ia;
    pi.pViewportState = &vp;
    pi.pRasterizationState = &rs;
    pi.pMultisampleState = &ms;
    pi.pDepthStencilState = &ds;
    pi.pColorBlendState = &cb;
    pi.pDynamicState = &dy;
    pi.layout = s_playout;
    pi.renderPass = s_pass[1];                        /* (the two passes are compatible) */
    if (vkCreateGraphicsPipelines(s_dev, s_pcache, 1, &pi, NULL, &p) != VK_SUCCESS) {
        fprintf(stderr, "rdr_vulkan: no pipeline for mode %d\n", m);
        return VK_NULL_HANDLE;
    }
    return p;
}

/* a pipeline, made now if the thread making them all has not come to it yet (whichever is
 * second lets its own go) */
static VkPipeline pipe_for(int m)
{
    VkPipeline p = __atomic_load_n(&s_pipes[m], __ATOMIC_ACQUIRE), had = VK_NULL_HANDLE;
    if (p || !(p = make_pipe(m)))
        return p;
    if (!__atomic_compare_exchange_n(&s_pipes[m], &had, p, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        vkDestroyPipeline(s_dev, p, NULL);
        p = had;
    }
    return p;
}

/* every pipeline made ahead, so that no picture waits for the driver to compile one */
static void *warm(void *arg)
{
    int m;
    (void)arg;
    for (m = 0; m < RDR_MODES && __atomic_load_n(&s_warming, __ATOMIC_ACQUIRE) == 1; m++)
        pipe_for(m);
    __atomic_store_n(&s_warming, 0, __ATOMIC_RELEASE);
    return NULL;
}

/* ---- start-up ----------------------------------------------------------------------------- */
static int has_ext(const VkExtensionProperties *e, uint32_t n, const char *name)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (!strcmp(e[i].extensionName, name))
            return 1;
    return 0;
}

static int make_instance(int *props2)
{
    VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
    VkInstanceCreateInfo ci = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
    VkExtensionProperties *ext = NULL;
    const char *const *hx = NULL;
    const char *want[8];
    uint32_t n = 0, nw = 0, nh = 0, i;
    vkEnumerateInstanceExtensionProperties(NULL, &n, NULL);
    ext = (VkExtensionProperties *)calloc(n + 1, sizeof *ext);
    vkEnumerateInstanceExtensionProperties(NULL, &n, ext);
    if (s_window && host_vk_extensions(&hx, &nh) && nh <= 7) {
        for (i = 0; i < nh; i++) {
            if (!has_ext(ext, n, hx[i]))
                break;
            want[nw++] = hx[i];
        }
        if (i < nh) {
            fprintf(stderr, "rdr_vulkan: no %s\n", hx[i]);
            nw = 0;
        }
    }
    *props2 = has_ext(ext, n, VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
    if (*props2)
        want[nw++] = VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME;
    free(ext);
    app.pApplicationName = "Diddy Kong Racing";
    app.apiVersion = VK_API_VERSION_1_0;
    ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = nw;
    ci.ppEnabledExtensionNames = want;
    return VK_OK(vkCreateInstance(&ci, NULL, &s_inst));
}

/* a queue of dev's that draws, and presents to the window if there is one: its family */
static int queue_of(VkPhysicalDevice dev, uint32_t *fam)
{
    VkQueueFamilyProperties qf[32];
    uint32_t nq = 32, j;
    vkGetPhysicalDeviceQueueFamilyProperties(dev, &nq, qf);
    for (j = 0; j < nq; j++) {
        VkBool32 pres = VK_TRUE;
        if (s_surface && vkGetPhysicalDeviceSurfaceSupportKHR(dev, j, s_surface, &pres) != VK_SUCCESS)
            pres = VK_FALSE;
        if ((qf[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) && pres) {
            *fam = j;
            return 1;
        }
    }
    return 0;
}

/* the window's colours: 8 bits each, as they are */
static int choose_format(void)
{
    VkSurfaceFormatKHR *f;
    uint32_t n = 0, i;
    int k;
    s_fmt = VK_FORMAT_B8G8R8A8_UNORM;
    s_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    if (!s_surface)
        return 1;
    vkGetPhysicalDeviceSurfaceFormatsKHR(s_phys, s_surface, &n, NULL);
    f = (VkSurfaceFormatKHR *)calloc(n + 1, sizeof *f);
    vkGetPhysicalDeviceSurfaceFormatsKHR(s_phys, s_surface, &n, f);
    if (n == 1 && f[0].format == VK_FORMAT_UNDEFINED) {   /* (any) */
        free(f);
        return 1;
    }
    for (k = 0; k < 2; k++) {
        const VkFormat want = k ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_B8G8R8A8_UNORM;
        for (i = 0; i < n; i++)
            if (f[i].format == want && f[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                s_fmt = want;
                free(f);
                return 1;
            }
    }
    free(f);
    fprintf(stderr, "rdr_vulkan: the window takes no 8-bit colours\n");
    return 0;
}

static int make_device(int props2)
{
    static const VkFormat deps[] = { VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT };
    VkPhysicalDevice devs[16];
    VkPhysicalDeviceProperties pr;
    VkPhysicalDeviceFeatures have, on;
    VkPhysicalDevicePresentIdFeaturesKHR idf = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR };
    VkPhysicalDevicePresentWaitFeaturesKHR waitf = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR };
    VkDeviceQueueCreateInfo qi = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
    VkDeviceCreateInfo ci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
    VkExtensionProperties *ext;
    const char *want[4];
    uint32_t nd = 16, ne = 0, nw = 0, i, fam;
    float prio = 1.0f;
    int pass, swap, waits;
    VkResult r = vkEnumeratePhysicalDevices(s_inst, &nd, devs);

    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || nd == 0) {
        fprintf(stderr, "rdr_vulkan: no graphics card (%d)\n", (int)r);
        return 0;
    }
    /* the first in the system's order that can draw in the window; one that is the
     * processor in disguise only when there is no other */
    s_phys = VK_NULL_HANDLE;
    for (pass = 0; pass < 2 && !s_phys; pass++)
        for (i = 0; i < nd && !s_phys; i++) {
            vkGetPhysicalDeviceProperties(devs[i], &pr);
            if ((pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) == pass && queue_of(devs[i], &fam)) {
                s_phys = devs[i];
                s_qfam = fam;
            }
        }
    if (!s_phys) {
        fprintf(stderr, "rdr_vulkan: no graphics card draws in this window\n");
        return 0;
    }
    vkGetPhysicalDeviceProperties(s_phys, &pr);
    vkGetPhysicalDeviceMemoryProperties(s_phys, &s_memprops);
    vkGetPhysicalDeviceFeatures(s_phys, &have);
    s_ubo_align = pr.limits.minUniformBufferOffsetAlignment < 16 ? 16 : pr.limits.minUniformBufferOffsetAlignment;
    if (!(pr.limits.framebufferColorSampleCounts & SAMPLES) || !(pr.limits.framebufferDepthSampleCounts & SAMPLES)) {
        fprintf(stderr, "rdr_vulkan: %s cannot multisample 4x\n", pr.deviceName);
        return 0;
    }
    s_dep_fmt = VK_FORMAT_UNDEFINED;
    for (i = 0; i < sizeof deps / sizeof deps[0] && !s_dep_fmt; i++) {
        VkFormatProperties fp;
        vkGetPhysicalDeviceFormatProperties(s_phys, deps[i], &fp);
        if (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
            s_dep_fmt = deps[i];
    }
    if (!s_dep_fmt || !choose_format())
        return 0;
    vkEnumerateDeviceExtensionProperties(s_phys, NULL, &ne, NULL);
    ext = (VkExtensionProperties *)calloc(ne + 1, sizeof *ext);
    vkEnumerateDeviceExtensionProperties(s_phys, NULL, &ne, ext);
    swap = has_ext(ext, ne, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    waits = props2 && has_ext(ext, ne, VK_KHR_PRESENT_ID_EXTENSION_NAME) &&
            has_ext(ext, ne, VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
    free(ext);
    if (s_surface && !swap)
        return 0;
    if (s_surface)
        want[nw++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    if (s_surface && waits) {                         /* can the driver tell when a picture is shown? */
        PFN_vkGetPhysicalDeviceFeatures2KHR ask =
            (PFN_vkGetPhysicalDeviceFeatures2KHR)vkGetInstanceProcAddr(s_inst, "vkGetPhysicalDeviceFeatures2KHR");
        VkPhysicalDeviceFeatures2 f2 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
        f2.pNext = &idf;
        idf.pNext = &waitf;
        if (ask)
            ask(s_phys, &f2);
        waits = idf.presentId && waitf.presentWait;
        if (waits) {
            want[nw++] = VK_KHR_PRESENT_ID_EXTENSION_NAME;
            want[nw++] = VK_KHR_PRESENT_WAIT_EXTENSION_NAME;
            ci.pNext = &idf;
        }
    }
    memset(&on, 0, sizeof on);
    on.depthClamp = have.depthClamp;
    s_depth_clamp = have.depthClamp != VK_FALSE;
    qi.queueFamilyIndex = s_qfam;
    qi.queueCount = 1;
    qi.pQueuePriorities = &prio;
    ci.queueCreateInfoCount = 1;
    ci.pQueueCreateInfos = &qi;
    ci.enabledExtensionCount = nw;
    ci.ppEnabledExtensionNames = want;
    ci.pEnabledFeatures = &on;
    if (!VK_OK(vkCreateDevice(s_phys, &ci, NULL, &s_dev)))
        return 0;
    vkGetDeviceQueue(s_dev, s_qfam, 0, &s_queue);
    p_wait_present = ci.pNext ? (PFN_vkWaitForPresentKHR)vkGetDeviceProcAddr(s_dev, "vkWaitForPresentKHR") : NULL;
    fprintf(stderr, "rdr: vulkan on %s\n", pr.deviceName);
    return 1;
}

static int make_layouts(void)
{
    VkDescriptorSetLayoutBinding b;
    VkDescriptorSetLayoutCreateInfo li = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    VkDescriptorSetLayout lays[3];
    VkPipelineLayoutCreateInfo pl = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
    VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, UBO_SETS };
    VkDescriptorPoolCreateInfo pi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
    VkSamplerCreateInfo si = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
    VkShaderModuleCreateInfo mi = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
    VkPipelineCacheCreateInfo ci = { VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };

    memset(&b, 0, sizeof b);
    li.bindingCount = 1;
    li.pBindings = &b;
    b.binding = 0;
    b.descriptorCount = 1;
    b.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
    b.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    if (!VK_OK(vkCreateDescriptorSetLayout(s_dev, &li, NULL, &s_lay_ubo)))
        return 0;
    b.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    b.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    if (!VK_OK(vkCreateDescriptorSetLayout(s_dev, &li, NULL, &s_lay_tex)))
        return 0;
    lays[0] = s_lay_ubo;
    lays[1] = lays[2] = s_lay_tex;
    pl.setLayoutCount = 3;
    pl.pSetLayouts = lays;
    if (!VK_OK(vkCreatePipelineLayout(s_dev, &pl, NULL, &s_playout)))
        return 0;
    pi.maxSets = UBO_SETS;
    pi.poolSizeCount = 1;
    pi.pPoolSizes = &ps;
    if (!VK_OK(vkCreateDescriptorPool(s_dev, &pi, NULL, &s_pool_ubo)))
        return 0;
    si.magFilter = si.minFilter = VK_FILTER_NEAREST;  /* (texels are fetched, not sampled) */
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (!VK_OK(vkCreateSampler(s_dev, &si, NULL, &s_nearest)))
        return 0;
    mi.codeSize = sizeof k_draw_vert;
    mi.pCode = k_draw_vert;
    if (!VK_OK(vkCreateShaderModule(s_dev, &mi, NULL, &s_vs)))
        return 0;
    mi.codeSize = sizeof k_draw_frag;
    mi.pCode = k_draw_frag;
    return VK_OK(vkCreateShaderModule(s_dev, &mi, NULL, &s_fs)) &&
           VK_OK(vkCreatePipelineCache(s_dev, &ci, NULL, &s_pcache));
}

static int make_frame(vframe *f)
{
    VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    VkFenceCreateInfo fi = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    VkSemaphoreCreateInfo si = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    VkCommandBuffer c[2];
    ai.commandPool = s_pool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 2;
    if (!VK_OK(vkAllocateCommandBuffers(s_dev, &ai, c)))
        return 0;
    f->cmd = c[0];
    f->upcmd = c[1];
    return VK_OK(vkCreateFence(s_dev, &fi, NULL, &f->fence)) &&
           VK_OK(vkCreateSemaphore(s_dev, &si, NULL, &f->acquire)) &&
           ring_make(&f->ubo, UBO_RING, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) &&
           ring_make(&f->vtx, VTX_RING, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) &&
           ring_make(&f->stage, TEX_RING, VK_BUFFER_USAGE_TRANSFER_SRC_BIT) && ubo_set(f);
}

/* ---- the window ---------------------------------------------------------------------------- */
/* what a swapchain's images were given, and it */
static void swap_destroy(void)
{
    uint32_t i;
    if (!s_swap)
        return;
    vkDeviceWaitIdle(s_dev);
    for (i = 0; i < s_nswap; i++) {
        if (s_swap_fb[i])
            vkDestroyFramebuffer(s_dev, s_swap_fb[i], NULL);
        if (s_swap_view[i])
            vkDestroyImageView(s_dev, s_swap_view[i], NULL);
        if (s_sem_done[i])
            vkDestroySemaphore(s_dev, s_sem_done[i], NULL);
    }
    vkDestroySwapchainKHR(s_dev, s_swap, NULL);
    free(s_sem_done);
    free(s_swap_img);
    free(s_swap_view);
    free(s_swap_fb);
    s_sem_done = NULL;
    s_swap_img = NULL;
    s_swap_view = NULL;
    s_swap_fb = NULL;
    s_swap = VK_NULL_HANDLE;
    s_nswap = 0;
    s_img = -1;
}

static uint32_t between(uint32_t x, uint32_t lo, uint32_t hi) { return x < lo ? lo : x > hi ? hi : x; }

/* a swapchain of the window's size as it is now, in the place of the one there is */
static int swap_make(void)
{
    VkSurfaceCapabilitiesKHR caps;
    VkSwapchainCreateInfoKHR ci = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
    VkSemaphoreCreateInfo sci = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    VkSwapchainKHR now = VK_NULL_HANDLE;
    VkResult r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(s_phys, s_surface, &caps);
    uint32_t i;
    int w, h;
    if (r == VK_ERROR_SURFACE_LOST_KHR) {             /* the window's surface went: another */
        swap_destroy();
        vkDestroySurfaceKHR(s_inst, s_surface, NULL);
        s_surface = VK_NULL_HANDLE;
        if (!host_vk_surface(s_window, s_inst, &s_surface)) {
            s_lost = 1;                               /* (device_ready() tries again) */
            return 0;
        }
        r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(s_phys, s_surface, &caps);
    }
    if (!vk_check(r, "surface"))
        return 0;
    host_window_pixels(&w, &h);
    if (caps.currentExtent.width != UINT32_MAX) {
        ci.imageExtent = caps.currentExtent;
    } else {                                          /* (Wayland: the window has the size of its pictures) */
        ci.imageExtent.width = between((uint32_t)w, caps.minImageExtent.width, caps.maxImageExtent.width);
        ci.imageExtent.height = between((uint32_t)h, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (!w || !h || !ci.imageExtent.width || !ci.imageExtent.height)
        return 0;                                     /* minimised */
    /* one on the screen, one waiting, one being drawn */
    ci.minImageCount = caps.minImageCount < 3 ? 3 : caps.minImageCount;
    if (caps.maxImageCount && ci.minImageCount > caps.maxImageCount)
        ci.minImageCount = caps.maxImageCount;
    ci.surface = s_surface;
    ci.imageFormat = s_fmt;
    ci.imageColorSpace = s_space;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
                          ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
    ci.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
                            ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                            : (VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha &
                                                            (0u - caps.supportedCompositeAlpha));
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;        /* each refresh the next, none torn, none dropped */
    ci.clipped = VK_TRUE;
    ci.oldSwapchain = s_swap;
    if (!VK_OK(vkCreateSwapchainKHR(s_dev, &ci, NULL, &now)))
        now = VK_NULL_HANDLE;
    swap_destroy();
    if (!(s_swap = now))
        return 0;
    s_swap_copy = (ci.imageUsage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0;
    s_swap_w = (int)ci.imageExtent.width;
    s_swap_h = (int)ci.imageExtent.height;
    s_win_w = w;
    s_win_h = h;
    s_stale = 0;
    s_age = 0;
    s_shown = 0;
    vkGetSwapchainImagesKHR(s_dev, s_swap, &s_nswap, NULL);
    s_swap_img = (VkImage *)calloc(s_nswap, sizeof *s_swap_img);
    s_swap_view = (VkImageView *)calloc(s_nswap, sizeof *s_swap_view);
    s_swap_fb = (VkFramebuffer *)calloc(s_nswap, sizeof *s_swap_fb);
    s_sem_done = (VkSemaphore *)calloc(s_nswap, sizeof *s_sem_done);
    vkGetSwapchainImagesKHR(s_dev, s_swap, &s_nswap, s_swap_img);
    for (i = 0; i < s_nswap; i++)
        if (!VK_OK(vkCreateSemaphore(s_dev, &sci, NULL, &s_sem_done[i])) ||
            !(s_swap_view[i] = make_view(s_swap_img[i], s_fmt, VK_IMAGE_ASPECT_COLOR_BIT))) {
            swap_destroy();
            return 0;
        }
    return 1;
}

/* ---- the device, up and down ---------------------------------------------------------------- */
static int device_up(void)
{
    VkCommandPoolCreateInfo pi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
    int f, i, props2;
    s_lost = 0;
    s_presents = s_window != NULL;
    if (!make_instance(&props2))
        return 0;
    if (s_window && !host_vk_surface(s_window, s_inst, &s_surface))
        s_surface = VK_NULL_HANDLE;
    if (s_window && !s_surface)
        return 0;
    if (!make_device(props2))
        return 0;
    pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pi.queueFamilyIndex = s_qfam;
    if (!VK_OK(vkCreateCommandPool(s_dev, &pi, NULL, &s_pool)) || !make_layouts() || !make_passes())
        return 0;
    for (f = 0; f < FRAMES; f++)
        if (!make_frame(&s_f[f]))
            return 0;
    for (i = 0; i < s_ntex; i++)                      /* the textures there were, again */
        if (s_tex[i].rgba && !tex_make(&s_tex[i]))
            return 0;
    s_warming = 1;
    if (!host_thread_start(warm, NULL))
        s_warming = 0;
    return 1;
}

static void device_down(void)
{
    int i, k;
    if (s_dev) {
        if (__atomic_load_n(&s_warming, __ATOMIC_ACQUIRE)) {   /* the pipelines' thread stops at the next */
            int going = 1;
            __atomic_compare_exchange_n(&s_warming, &going, 2, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
            while (__atomic_load_n(&s_warming, __ATOMIC_ACQUIRE))
                host_sleep_ms(1);
        }
        vkDeviceWaitIdle(s_dev);
        swap_destroy();
        targets_destroy();
        for (i = 0; i < FRAMES; i++) {
            vframe *f = &s_f[i];
            reap(f);
            ring_destroy(&f->ubo);
            ring_destroy(&f->vtx);
            ring_destroy(&f->stage);
            if (f->fence)
                vkDestroyFence(s_dev, f->fence, NULL);
            if (f->acquire)
                vkDestroySemaphore(s_dev, f->acquire, NULL);
            free(f->dead);
            free(f->old);
            memset(f, 0, sizeof *f);
        }
        ring_destroy(&s_read);
        for (i = 0; i < s_ntex; i++)
            tex_destroy(&s_tex[i]);
        for (i = 0; i < s_npools; i++)
            vkDestroyDescriptorPool(s_dev, s_pools[i], NULL);
        s_npools = s_pool_left = s_nsets = 0;
        for (i = 0; i < NCLASS; i++) {
            for (k = 0; k < s_blocks[i].nmem; k++)
                vkFreeMemory(s_dev, s_blocks[i].mem[k], NULL);
            free(s_blocks[i].mem);
            free(s_blocks[i].free);
            memset(&s_blocks[i], 0, sizeof s_blocks[i]);
        }
        for (i = 0; i < RDR_MODES; i++) {
            if (s_pipes[i])
                vkDestroyPipeline(s_dev, s_pipes[i], NULL);
            s_pipes[i] = VK_NULL_HANDLE;
        }
#define GONE(fn, x) do { if (x) fn(s_dev, x, NULL); x = VK_NULL_HANDLE; } while (0)
        GONE(vkDestroyPipelineCache, s_pcache);
        GONE(vkDestroyShaderModule, s_vs);
        GONE(vkDestroyShaderModule, s_fs);
        GONE(vkDestroySampler, s_nearest);
        GONE(vkDestroyDescriptorPool, s_pool_ubo);
        GONE(vkDestroyPipelineLayout, s_playout);
        GONE(vkDestroyDescriptorSetLayout, s_lay_ubo);
        GONE(vkDestroyDescriptorSetLayout, s_lay_tex);
        GONE(vkDestroyRenderPass, s_pass[0]);
        GONE(vkDestroyRenderPass, s_pass[1]);
        GONE(vkDestroyCommandPool, s_pool);
#undef GONE
        vkDestroyDevice(s_dev, NULL);
        s_dev = VK_NULL_HANDLE;
    }
    if (s_surface)
        vkDestroySurfaceKHR(s_inst, s_surface, NULL);
    s_surface = VK_NULL_HANDLE;
    if (s_inst)
        vkDestroyInstance(s_inst, NULL);
    s_inst = VK_NULL_HANDLE;
    s_fr = s_f;
    s_open = s_drawing = s_up_rec = 0;
    s_kept = NULL;
}

/* The device stays, with all its textures: only the surface goes, and comes again */
int rdr_window_now(void *window)
{
    VkBool32 pres = VK_FALSE;
    if (window == s_window)
        return 0;
    s_window = window;
    if (!s_dev || s_lost)
        return 1;
    if (s_img >= 0) {                                 /* an image it gave, not drawn into: its semaphore */
        VkSemaphoreCreateInfo si = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        vkDeviceWaitIdle(s_dev);
        vkDestroySemaphore(s_dev, s_fr->acquire, NULL);
        s_fr->acquire = VK_NULL_HANDLE;
        if (!VK_OK(vkCreateSemaphore(s_dev, &si, NULL, &s_fr->acquire)))
            s_lost = 1;
    }
    swap_destroy();
    if (s_surface)
        vkDestroySurfaceKHR(s_inst, s_surface, NULL);
    s_surface = VK_NULL_HANDLE;
    if (window && (!s_presents || !host_vk_surface(window, s_inst, &s_surface) ||
                   vkGetPhysicalDeviceSurfaceSupportKHR(s_phys, s_qfam, s_surface, &pres) != VK_SUCCESS || !pres))
        s_lost = 1;                                   /* (all of it anew, for this window) */
    return 1;
}

int rdr_init(void)
{
    if (s_ntex)
        return 1;
    s_tex = (vtex *)room(NULL, &s_captex, 1024, sizeof *s_tex);
    memset(&s_tex[0], 0, sizeof *s_tex);              /* handle 0: no texture, reads zero */
    s_tex[0].rgba = (uint8_t *)calloc(1, 4);
    s_tex[0].w = s_tex[0].h = 1;
    s_tex[0].cls = -1;
    s_ntex = 1;
    if (device_up())
        return 1;
    device_down();
    s_ntex = 0;
    return 0;
}

/* a lost device made again, at once and then every second until it can be: 1 when there
 * is one */
static int device_ready(void)
{
    static uint64_t next;
    uint64_t now;
    if (s_dev && !s_lost)
        return 1;
    if (!s_ntex || (now = host_ticks_ns()) < next)
        return 0;
    fprintf(stderr, "rdr_vulkan: the graphics card was lost: made again\n");
    device_down();
    if (device_up()) {
        next = 0;
        return 1;
    }
    device_down();
    s_lost = 1;
    next = now + 1000000000ull;
    return 0;
}

/* ---- a picture ------------------------------------------------------------------------------- */
static void fence_wait(vframe *f)
{
    if (f->submitted) {
        VK_OK(vkWaitForFences(s_dev, 1, &f->fence, VK_TRUE, UINT64_MAX));
        f->submitted = 0;
    }
}

/* the next picture's things, once the one that had them has finished: the older of the two */
static void frame_open(void)
{
    if (s_open)
        return;
    s_fr = &s_f[(s_fr - s_f + 1) % FRAMES];
    if (s_kept == s_fr)
        s_kept = NULL;
    fence_wait(s_fr);
    reap(s_fr);
    s_fr->ubo.used = s_fr->vtx.used = s_fr->stage.used = 0;
    s_open = 1;
}

int rdr_frame_wait(void)
{
    int tries, w, h;
    if (!device_ready())
        return 0;
    if (s_img >= 0)                                   /* (the last one it gave was not drawn into) */
        return 1;
    if (!s_window || !s_surface || !host_window_shown())
        return 0;
    host_window_pixels(&w, &h);
    if (w <= 0 || h <= 0)
        return 0;
    frame_open();
    if (s_swap && p_wait_present && s_shown > 1)      /* the picture before the last is on the screen */
        p_wait_present(s_dev, s_swap, s_shown - 1, SHOW_NS);
    for (tries = 0; tries < 3 && !s_lost; tries++) {
        uint32_t i;
        VkResult r;
        if ((!s_swap || s_stale || w != s_win_w || h != s_win_h) && !swap_make())
            return 0;
        r = vkAcquireNextImageKHR(s_dev, s_swap, SHOW_NS, s_fr->acquire, VK_NULL_HANDLE, &i);
        if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) {
            if (could_be_better(r))
                s_stale = 1;
            s_img = (int)i;
            return 1;
        }
        if (r == VK_TIMEOUT || r == VK_NOT_READY)
            return 0;
        s_stale = 1;
        if (r != VK_ERROR_OUT_OF_DATE_KHR && r != VK_ERROR_SURFACE_LOST_KHR) {
            vk_check(r, "vkAcquireNextImageKHR");
            return 0;
        }
    }
    return 0;
}

/* the draw being gathered (count 0: none) */
static struct {
    int mode, sc[4], tex[NTEX];
    U u;
    uint32_t first, count;                            /* vertices in the picture's ring */
    RdrState st;                                      /* the state of the last draw added, */
    int depth;                                        /* and whether it tested depth */
} s_b;

void rdr_frame_begin(float fb_w, float fb_h, int keep)
{
    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkRenderPassBeginInfo rb = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
    VkClearValue cv[2];
    VkFramebuffer fb;
    VkViewport v;
    int tw, th, window;
    if (s_drawing || !device_ready())
        return;
    s_frames++;
    frame_open();
    if (s_img >= 0) {
        tw = s_swap_w;
        th = s_swap_h;
    } else {
        int w, h;
        host_window_pixels(&w, &h);
        rdr_target_size(w, h, &tw, &th);
    }
    if ((tw != s_tw || th != s_th) && !targets_make(tw, th))
        return;
    window = s_img >= 0 && !(keep && s_swap_copy);    /* (one that cannot be copied to is not read back) */
    s_keep = keep && !window;
    if (!(fb = fb_for(window)))
        return;
    s_fb_w = fb_w;
    s_fb_h = fb_h;
    s_sx = (float)s_tw / fb_w;
    s_sy = (float)s_th / fb_h;
    memset(&s_bound, 0, sizeof s_bound);
    s_bound.uo = s_bound.ulast = -1;
    s_b.count = 0;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!VK_OK(vkBeginCommandBuffer(s_fr->cmd, &bi)))
        return;
    memset(cv, 0, sizeof cv);
    cv[0].color.float32[3] = 1.0f;
    cv[1].depthStencil.depth = 1.0f;
    rb.renderPass = s_pass[window ? 0 : 1];
    rb.framebuffer = fb;
    rb.renderArea.extent.width = (uint32_t)s_tw;
    rb.renderArea.extent.height = (uint32_t)s_th;
    rb.clearValueCount = 2;
    rb.pClearValues = cv;
    vkCmdBeginRenderPass(s_fr->cmd, &rb, VK_SUBPASS_CONTENTS_INLINE);
    v.x = v.y = 0;
    v.width = (float)s_tw;
    v.height = (float)s_th;
    v.minDepth = 0;
    v.maxDepth = 1;
    vkCmdSetViewport(s_fr->cmd, 0, 1, &v);
    vkCmdSetDepthBias(s_fr->cmd, RDR_DECAL_UNITS, 0, rdr_decal_slope(s_sy));
    s_drawing = window ? 1 : 2;
}

static void uniforms(const RdrState *st, U *u)
{
    int c, k;
    memset(u, 0, sizeof *u);
    for (c = 0; c < 2; c++)
        for (k = 0; k < 4; k++) {
            u->cc[c * 2][k] = st->cc.rgb[c][k];
            u->cc[c * 2 + 1][k] = st->cc.a[c][k];
        }
    memcpy(u->prim, st->prim, sizeof u->prim);
    memcpy(u->env, st->env, sizeof u->env);
    memcpy(u->fog, st->fog, sizeof u->fog);
    memcpy(u->blendc, st->blend, sizeof u->blendc);
    u->plod = st->prim_lod_frac;
    u->scale = s_sy;
    u->cycle = st->cycle;
    u->filter = st->filter;
    u->fog_blend = st->fog_blend;
    u->fog_at[0] = st->fog_from;
    u->fog_at[1] = st->fog_step;
    u->fog_at[2] = (float)st->fog_shared;
    memcpy(u->fog_share, st->fog_share, sizeof u->fog_share);
    u->alpha_cmp = st->alpha_compare;
    u->balpha = st->blend_alpha;
    u->fb[0] = s_fb_w;
    u->fb[1] = s_fb_h;
    u->seed = (int)s_frames;
    for (k = 0; k < NTEX; k++) {
        const RdrTile *t = &st->tile[k];
        if (!t->tex)
            continue;
        u->ntex |= 1 << k;
        u->tile[k].org[0] = t->s0;
        u->tile[k].org[1] = t->t0;
        u->tile[k].org[2] = t->sscale;
        u->tile[k].org[3] = t->tscale;
        u->tile[k].size[0] = t->w;
        u->tile[k].size[1] = t->h;
        u->tile[k].size[2] = t->mask_s;
        u->tile[k].size[3] = t->mask_t;
        u->tile[k].wrap[0] = t->clamp_s;
        u->tile[k].wrap[1] = t->clamp_t;
        u->tile[k].wrap[2] = t->mirror_s;
        u->tile[k].wrap[3] = t->mirror_t;
        u->tile[k].cl[0] = t->clamp_w;
        u->tile[k].cl[1] = t->clamp_h;
    }
}

/* the gathered draw, into the command buffer: what changed bound, then the draw */
static void flush(void)
{
    VkCommandBuffer c = s_fr->cmd;
    VkDescriptorSet sets[1 + NTEX];
    VkPipeline p;
    uint32_t n = s_b.count, dyn;
    int64_t uo;
    int k;
    s_b.count = 0;
    if (!n || !s_drawing)
        return;
    if (!(p = pipe_for(s_b.mode)))
        return;
    uo = s_bound.ulast;
    if (uo < 0 || memcmp(&s_b.u, &s_bound.u, sizeof s_b.u)) {
        int anew = 0;
        uo = ring_take(&s_fr->ubo, sizeof s_b.u, s_ubo_align, &anew);
        if (uo < 0 || (anew && !ubo_set(s_fr)))
            return;
        if (anew)
            s_bound.uo = -1;
        memcpy(s_fr->ubo.map + uo, &s_b.u, sizeof s_b.u);
        memcpy(&s_bound.u, &s_b.u, sizeof s_b.u);
        s_bound.ulast = uo;
    }
    if (memcmp(s_b.sc, s_bound.sc, sizeof s_b.sc)) {
        VkRect2D sc;
        sc.offset.x = s_b.sc[0];
        sc.offset.y = s_b.sc[1];
        sc.extent.width = (uint32_t)(s_b.sc[2] - s_b.sc[0]);
        sc.extent.height = (uint32_t)(s_b.sc[3] - s_b.sc[1]);
        vkCmdSetScissor(c, 0, 1, &sc);
        memcpy(s_bound.sc, s_b.sc, sizeof s_b.sc);
    }
    if (p != s_bound.pipe) {
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
        s_bound.pipe = p;
    }
    if (!s_bound.sets || uo != s_bound.uo || memcmp(s_bound.tex, s_b.tex, sizeof s_b.tex)) {
        sets[0] = s_fr->set_ubo;
        for (k = 0; k < NTEX; k++)
            sets[1 + k] = s_tex[s_b.tex[k]].set;
        dyn = (uint32_t)uo;
        vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, s_playout, 0, 1 + NTEX, sets, 1, &dyn);
        memcpy(s_bound.tex, s_b.tex, sizeof s_b.tex);
        s_bound.sets = 1;
        s_bound.uo = uo;
    }
    if (!s_bound.vtx) {                               /* the whole ring: a draw starts at its first vertex */
        VkDeviceSize off = 0;
        vkCmdBindVertexBuffers(c, 0, 1, &s_fr->vtx.buf, &off);
        s_bound.vtx = 1;
    }
    vkCmdDraw(c, n, 1, s_b.first, 0);
}

static void draw(const RdrState *st, const RdrVtx *v, int n, int depth)
{
    const VkDeviceSize bytes = (VkDeviceSize)n * sizeof *v;
    int64_t o;
    int anew = 0;
    if (!s_drawing || n <= 0)
        return;
    /* the last draw's state again: straight into its run */
    if (!(s_b.count && depth == s_b.depth && !memcmp(st, &s_b.st, sizeof *st))) {
        U u;
        int sc[4], h[NTEX], mode, k;
        if (!rdr_scissor(st, s_sx, s_sy, s_tw, s_th, sc))
            return;
        mode = rdr_mode(st, depth);
        uniforms(st, &u);
        rdr_handles(st, h);
        for (k = 0; k < NTEX; k++)
            if (h[k] <= 0 || h[k] >= s_ntex || !s_tex[h[k]].view)
                h[k] = 0;
        if (!s_b.count || mode != s_b.mode || memcmp(sc, s_b.sc, sizeof sc) || memcmp(h, s_b.tex, sizeof h) ||
            memcmp(&u, &s_b.u, sizeof u)) {
            flush();
            s_b.mode = mode;
            memcpy(s_b.sc, sc, sizeof sc);
            memcpy(s_b.tex, h, sizeof h);
            memcpy(&s_b.u, &u, sizeof u);
        }
        memcpy(&s_b.st, st, sizeof *st);
        s_b.depth = depth;
    }
    if (s_fr->vtx.used + bytes > s_fr->vtx.size)      /* (the ring that is there has the run so far) */
        flush();
    if ((o = ring_take(&s_fr->vtx, bytes, sizeof *v, &anew)) < 0)
        return;
    if (anew)
        s_bound.vtx = 0;
    memcpy(s_fr->vtx.map + o, v, (size_t)bytes);
    if (!s_b.count)
        s_b.first = (uint32_t)((size_t)o / sizeof *v);
    s_b.count += (uint32_t)n;
}

void rdr_triangles(const RdrState *st, const RdrVtx *v, int n)
{
    draw(st, v, n, 1);
}

void rdr_rect(const RdrState *st, float x0, float y0, float x1, float y1, float s, float t, float dsdx,
              float dtdy, int fill, const float rgba[4])
{
    RdrVtx q[RDR_RECT_VTX];
    RdrState f;
    int n;
    if (!s_drawing)
        return;
    n = rdr_rect_vertices(st, x0, y0, x1, y1, s, t, dsdx, dtdy, fill, rgba, s_sx, s_sy, &f, q);
    draw(&f, q, n, 0);
}

void rdr_clear_depth(void)
{
    VkClearAttachment a;
    VkClearRect r;
    if (!s_drawing)
        return;
    flush();
    memset(&a, 0, sizeof a);
    a.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    a.clearValue.depthStencil.depth = 1.0f;
    memset(&r, 0, sizeof r);
    r.rect.extent.width = (uint32_t)s_tw;
    r.rect.extent.height = (uint32_t)s_th;
    r.layerCount = 1;
    vkCmdClearAttachments(s_fr->cmd, 1, &a, 1, &r);
}

/* s_color, where the picture has been drawn to be kept: into the window's image, and into a
 * buffer the processor can read */
static void keep_record(VkCommandBuffer c)
{
    VkDeviceSize n = (VkDeviceSize)s_tw * (VkDeviceSize)s_th * 4;
    if (s_img >= 0) {
        VkImageCopy cp;
        memset(&cp, 0, sizeof cp);
        cp.srcSubresource.aspectMask = cp.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        cp.srcSubresource.layerCount = cp.dstSubresource.layerCount = 1;
        cp.extent.width = (uint32_t)s_tw;
        cp.extent.height = (uint32_t)s_th;
        cp.extent.depth = 1;
        barrier(c, s_swap_img[s_img], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        vkCmdCopyImage(c, s_color, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s_swap_img[s_img],
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
        barrier(c, s_swap_img[s_img], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                VK_ACCESS_TRANSFER_WRITE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    }
    if (!s_keep)
        return;
    if (s_read.size < n) {
        vkDeviceWaitIdle(s_dev);                      /* (a picture before may be on its way there) */
        ring_destroy(&s_read);
        if (!ring_make(&s_read, n, VK_BUFFER_USAGE_TRANSFER_DST_BIT)) {
            s_keep = 0;
            return;
        }
    }
    {
        VkBufferImageCopy cp;
        VkBufferMemoryBarrier b = { VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER };
        memset(&cp, 0, sizeof cp);
        cp.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        cp.imageSubresource.layerCount = 1;
        cp.imageExtent.width = (uint32_t)s_tw;
        cp.imageExtent.height = (uint32_t)s_th;
        cp.imageExtent.depth = 1;
        vkCmdCopyImageToBuffer(c, s_color, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s_read.buf, 1, &cp);
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_HOST_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;   /* (or the next copy) */
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.buffer = s_read.buf;
        b.size = VK_WHOLE_SIZE;
        vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 1, &b, 0, NULL);
    }
    s_read_w = s_tw;
    s_read_h = s_th;
}

void rdr_frame_end(void)
{
    const VkPipelineStageFlags wait_st = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO };
    VkPresentInfoKHR pr = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
    VkPresentIdKHR id = { VK_STRUCTURE_TYPE_PRESENT_ID_KHR };
    VkCommandBuffer cmds[2];
    uint32_t ncmd = 0, img;
    VkResult r;
    if (!s_drawing)
        return;
    flush();
    vkCmdEndRenderPass(s_fr->cmd);
    if (s_drawing == 2)
        keep_record(s_fr->cmd);
    s_drawing = 0;
    VK_OK(vkEndCommandBuffer(s_fr->cmd));
    if (s_up_rec) {                                   /* the textures made for it, first */
        VK_OK(vkEndCommandBuffer(s_fr->upcmd));
        s_up_rec = 0;
        cmds[ncmd++] = s_fr->upcmd;
    }
    cmds[ncmd++] = s_fr->cmd;
    si.commandBufferCount = ncmd;
    si.pCommandBuffers = cmds;
    if (s_img >= 0) {
        si.waitSemaphoreCount = 1;
        si.pWaitSemaphores = &s_fr->acquire;
        si.pWaitDstStageMask = &wait_st;
        si.signalSemaphoreCount = 1;
        si.pSignalSemaphores = &s_sem_done[s_img];
    }
    vkResetFences(s_dev, 1, &s_fr->fence);
    if (!VK_OK(vkQueueSubmit(s_queue, 1, &si, s_fr->fence))) {
        s_lost = 1;                                   /* (its uploads are gone with it: all of it anew) */
        return;
    }
    s_fr->submitted = 1;
    s_kept = s_keep ? s_fr : NULL;
    s_open = 0;
    if (s_img < 0)
        return;
    img = (uint32_t)s_img;
    s_img = -1;
    s_shown++;
    pr.waitSemaphoreCount = 1;
    pr.pWaitSemaphores = &s_sem_done[img];
    pr.swapchainCount = 1;
    pr.pSwapchains = &s_swap;
    pr.pImageIndices = &img;
    if (p_wait_present) {
        id.swapchainCount = 1;
        id.pPresentIds = &s_shown;
        pr.pNext = &id;
    }
    r = vkQueuePresentKHR(s_queue, &pr);
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) {
        if (could_be_better(r))
            s_stale = 1;
        s_age++;
        dkr_frames_shown = dkr_frames_shown < 0 ? 1 : dkr_frames_shown + 1;
    } else {
        s_stale = 1;
        if (r != VK_ERROR_OUT_OF_DATE_KHR && r != VK_ERROR_SURFACE_LOST_KHR)
            vk_check(r, "vkQueuePresentKHR");
    }
}

/* the last picture read back, if it was kept (it waits for the card) */
const uint32_t *rdr_frame_pixels(int *w, int *h)
{
    size_t n, i;
    *w = *h = 0;
    if (!s_kept || s_lost)
        return NULL;
    fence_wait(s_kept);
    if (s_lost)
        return NULL;
    n = (size_t)s_read_w * (size_t)s_read_h;
    if (n > s_npixels) {
        s_npixels = n;
        s_pixels = (uint32_t *)realloc(s_pixels, n * 4);
    }
    memcpy(s_pixels, s_read.map, n * 4);              /* BGRA = 0xAARRGGBB little-endian */
    if (s_fmt == VK_FORMAT_R8G8B8A8_UNORM)
        for (i = 0; i < n; i++) {
            uint32_t p = s_pixels[i];
            s_pixels[i] = (p & 0xFF00FF00u) | (p & 0xFF) << 16 | (p >> 16 & 0xFF);
        }
    *w = s_read_w;
    *h = s_read_h;
    return s_pixels;
}
