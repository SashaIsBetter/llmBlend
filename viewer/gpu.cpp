#include "window.h"
namespace {
struct Vertex {
  V point, color;
  float props[4];
};
struct Push {
  float matrix[16], rows[12], sun[4];
};
struct GPU : QVulkanWindowRenderer {
  View *w;
  QVulkanDeviceFunctions *f = nullptr;
  VkDevice dev{};
  VkPipelineLayout layout{};
  VkPipeline pipeline{};
  VkBuffer buffer{};
  VkDeviceMemory memory{};
  int generation = -1;
  explicit GPU(View *win) : w(win) {}
  void ok(VkResult result) {
    if (result != VK_SUCCESS)
      qFatal("Vulkan error %d", int(result));
  }
  VkShaderModule module(QString name) {
    QFile file(QCoreApplication::applicationDirPath() + "/studio." + name +
               ".spv");
    if (!file.open(QIODevice::ReadOnly))
      qFatal("Shader missing");
    auto bytes = file.readAll();
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = bytes.size();
    info.pCode = reinterpret_cast<const uint32_t *>(bytes.constData());
    VkShaderModule s;
    ok(f->vkCreateShaderModule(dev, &info, nullptr, &s));
    return s;
  }
  void initResources() override {
    dev = w->device();
    f = w->vulkanInstance()->deviceFunctions(dev);
    VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT |
                                  VK_SHADER_STAGE_FRAGMENT_BIT,
                              0, sizeof(Push)};
    VkPipelineLayoutCreateInfo li{
        VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.pushConstantRangeCount = 1;
    li.pPushConstantRanges = &range;
    ok(f->vkCreatePipelineLayout(dev, &li, nullptr, &layout));
    VkPipelineShaderStageCreateInfo stages[2]{};
    for (int i = 0; i < 2; i++) {
      auto &s = stages[i];
      s.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
      s.stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
      s.module = module(i                                        ? "frag"
                        : qEnvironmentVariableIsSet("LLMB_HLSL") ? "hlsl"
                                                                 : "vert");
      s.pName = "main";
    }
    VkVertexInputBindingDescription binding{0, sizeof(Vertex),
                                            VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attr[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 24}};
    VkPipelineVertexInputStateCreateInfo vi{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = attr;
    VkPipelineInputAssemblyStateCreateInfo ia{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = w->sampleCountFlagBits();
    VkPipelineDepthStencilStateCreateInfo ds{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthWriteEnable = ds.depthTestEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = 15;
    VkPipelineColorBlendStateCreateInfo bc{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    bc.attachmentCount = 1;
    bc.pAttachments = &ba;
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT,
                               VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{
        VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = states;
    VkGraphicsPipelineCreateInfo pi{
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pi.stageCount = 2;
    pi.pStages = stages;
    pi.pVertexInputState = &vi;
    pi.pInputAssemblyState = &ia;
    pi.pViewportState = &vp;
    pi.pRasterizationState = &rs;
    pi.pMultisampleState = &ms;
    pi.pDepthStencilState = &ds;
    pi.pColorBlendState = &bc;
    pi.pDynamicState = &dy;
    pi.layout = layout;
    pi.renderPass = w->defaultRenderPass();
    ok(f->vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pi, nullptr,
                                    &pipeline));
    for (auto &s : stages)
      f->vkDestroyShaderModule(dev, s.module, nullptr);
  }
  void clear() {
    if (buffer)
      f->vkDestroyBuffer(dev, buffer, nullptr);
    if (memory)
      f->vkFreeMemory(dev, memory, nullptr);
    buffer = {};
    memory = {};
  }
  void releaseResources() override {
    clear();
    generation = -1;
    f->vkDestroyPipeline(dev, pipeline, nullptr);
    f->vkDestroyPipelineLayout(dev, layout, nullptr);
  }
  void upload() {
    f->vkDeviceWaitIdle(dev);
    clear();
    generation = w->generation;
    size_t count = 0;
    for (auto &m : w->scene.meshes)
      count += m.indices.size();
    if (!count)
      return;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = count * sizeof(Vertex);
    info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    ok(f->vkCreateBuffer(dev, &info, nullptr, &buffer));
    VkMemoryRequirements req;
    f->vkGetBufferMemoryRequirements(dev, buffer, &req);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = req.size;
    alloc.memoryTypeIndex = w->hostVisibleMemoryIndex();
    ok(f->vkAllocateMemory(dev, &alloc, nullptr, &memory));
    ok(f->vkBindBufferMemory(dev, buffer, memory, 0));
    void *addr;
    ok(f->vkMapMemory(dev, memory, 0, req.size, 0, &addr));
    auto p = static_cast<Vertex *>(addr);
    for (auto &m : w->scene.meshes) {
      bool gas = !w->plume.empty() && m.id == w->scene.gas["id"].toString();
      for (int j = 0; j < m.indices.size(); j++) {
        auto uv = m.corners.empty() ? manifold::vec2{} : m.corners[j];
        auto shade = m.shader.base;
        if (gas)
          shade = w->plume[m.indices[j] / 4];
        if (!m.shader.code.empty()) {
          int i = j - j % 3;
          auto x = m.points[m.indices[i]];
          shade = m.shader.eval(m.points[m.indices[j]],
                                cross(m.points[m.indices[i + 1]] - x,
                                      m.points[m.indices[i + 2]] - x)
                                    .normalized(),
                                V(uv.x, uv.y, 0));
        }
        *p++ = {m.points[m.indices[j]],
                m.sampleColor(uv, shade.color),
                {shade.metal, shade.rough, shade.emission,
                 m.texture == "checker" ? 1.f
                 : m.texture == "bands" ? 2.f
                                        : 0.f}};
      }
    }
    VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
    range.memory = memory;
    range.size = VK_WHOLE_SIZE;
    ok(f->vkFlushMappedMemoryRanges(dev, 1, &range));
    f->vkUnmapMemory(dev, memory);
  }
  void startNextFrame() override {
    if (generation != w->generation)
      upload();
    auto cmd = w->currentCommandBuffer();
    auto size = w->swapChainImageSize();
    VkClearValue colors[3]{};
    colors[0].color = {{.082f, .103f, .136f, 1}};
    colors[1].depthStencil = {1, 0};
    colors[2] = colors[0];
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = w->defaultRenderPass();
    begin.framebuffer = w->currentFramebuffer();
    begin.renderArea.extent = {uint32_t(size.width()), uint32_t(size.height())};
    begin.clearValueCount =
        w->sampleCountFlagBits() == VK_SAMPLE_COUNT_1_BIT ? 2 : 3;
    begin.pClearValues = colors;
    f->vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    if (buffer) {
      f->vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
      VkViewport vp{0, 0, float(size.width()), float(size.height()), 0, 1};
      f->vkCmdSetViewport(cmd, 0, 1, &vp);
      f->vkCmdSetScissor(cmd, 0, 1, &begin.renderArea);
      VkDeviceSize offset = 0;
      f->vkCmdBindVertexBuffers(cmd, 0, 1, &buffer, &offset);
      Push push{};
      auto matrix = w->clipCorrectionMatrix() * w->camera();
      memcpy(push.matrix, matrix.constData(), 64);
      int first = 0;
      for (auto &m : w->scene.meshes) {
        if (m.indices.empty())
          continue;
        for (int i = 0; i < 3; i++) {
          for (int j = 0; j < 4; j++)
            push.rows[i * 4 + j] = m.world(i, j);
          push.sun[i] = w->scene.light[i] * std::max(.0001f, w->scene.power);
        }
        push.sun[3] = (w->selected == m.id) + 2 * w->wire;
        f->vkCmdPushConstants(cmd, layout,
                              VK_SHADER_STAGE_VERTEX_BIT |
                                  VK_SHADER_STAGE_FRAGMENT_BIT,
                              0, sizeof(Push), &push);
        f->vkCmdDraw(cmd, m.indices.size(), 1, first, 0);
        first += m.indices.size();
      }
    }
    f->vkCmdEndRenderPass(cmd);
    w->frameReady();
  }
};
} // namespace
QVulkanWindowRenderer *View::createRenderer() { return new GPU(this); }
