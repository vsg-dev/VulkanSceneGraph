/* <editor-fold desc="MIT License">

Copyright(c) 2018 Robert Osfield

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

</editor-fold> */

#include <vsg/io/Logger.h>
#include <vsg/vk/MemoryBufferPools.h>

#include <algorithm>
#include <chrono>

using namespace vsg;

MemoryBufferPools::MemoryBufferPools(const std::string& in_name, ref_ptr<Device> in_device, const ResourceRequirements& in_resourceRequirements) :
    name(in_name),
    device(in_device),
    minimumBufferSize(in_resourceRequirements.minimumBufferSize),
    minimumDeviceMemorySize(in_resourceRequirements.minimumDeviceMemorySize)
{
}

VkDeviceSize MemoryBufferPools::computeMemoryTotalAvailable() const
{
    std::scoped_lock<std::mutex> lock(_mutex);

    VkDeviceSize totalAvailableSize = 0;
    for (auto& deviceMemory : memoryPools)
    {
        totalAvailableSize += deviceMemory->totalAvailableSize();
    }
    return totalAvailableSize;
}

VkDeviceSize MemoryBufferPools::computeMemoryTotalReserved() const
{
    std::scoped_lock<std::mutex> lock(_mutex);

    VkDeviceSize totalReservedSize = 0;
    for (auto& deviceMemory : memoryPools)
    {
        totalReservedSize += deviceMemory->totalReservedSize();
    }
    return totalReservedSize;
}

VkDeviceSize MemoryBufferPools::computeBufferTotalAvailable() const
{
    std::scoped_lock<std::mutex> lock(_mutex);

    VkDeviceSize totalAvailableSize = 0;
    for (auto& buffer : bufferPools)
    {
        totalAvailableSize += buffer->totalAvailableSize();
    }
    return totalAvailableSize;
}

VkDeviceSize MemoryBufferPools::computeBufferTotalReserved() const
{
    std::scoped_lock<std::mutex> lock(_mutex);

    VkDeviceSize totalReservedSize = 0;
    for (auto& buffer : bufferPools)
    {
        totalReservedSize += buffer->totalReservedSize();
    }
    return totalReservedSize;
}

ref_ptr<BufferInfo> MemoryBufferPools::reserveBuffer(VkDeviceSize totalSize, VkDeviceSize alignment, VkBufferUsageFlags bufferUsageFlags, VkSharingMode sharingMode, VkMemoryPropertyFlags memoryPropertiesFlags)
{
    alignment = sharedBufferAlignment(bufferUsageFlags, alignment);
    ref_ptr<BufferInfo> bufferInfo = BufferInfo::create();

    {
        std::scoped_lock<std::mutex> lock(_mutex);
        for (auto& bufferFromPool : bufferPools)
        {
            if (bufferFromPool->usage == bufferUsageFlags &&
                bufferFromPool->getDeviceMemory(device->deviceID)->getMemoryPropertyFlags() == memoryPropertiesFlags &&
                bufferFromPool->maximumAvailableSpace() >= totalSize)
            {
                MemorySlots::OptionalOffset reservedBufferSlot = bufferFromPool->reserve(totalSize, alignment);
                if (reservedBufferSlot.first)
                {
                    bufferInfo->buffer = bufferFromPool;
                    bufferInfo->offset = reservedBufferSlot.second;
                    bufferInfo->range = totalSize;
                    return bufferInfo;
                }
            }
        }

        VkDeviceSize availableMemory = device->availableMemory(memoryPropertiesFlags, allocatedMemoryLimit);
        if (totalSize > availableMemory)
        {
            // info("MemoryBufferPools::reserveBuffer(", totalSize, ") insufficient memory ", availableMemory);
            return {};
        }

        VkDeviceSize deviceSize = std::max(totalSize, std::min(availableMemory, minimumBufferSize));

        bufferInfo->buffer = Buffer::create(deviceSize, bufferUsageFlags, sharingMode);
        bufferInfo->buffer->compile(device);

        MemorySlots::OptionalOffset reservedBufferSlot = bufferInfo->buffer->reserve(totalSize, alignment);
        bufferInfo->offset = reservedBufferSlot.second;
        bufferInfo->range = totalSize;

        //debug(name, " : Created new Buffer ", bufferInfo->buffer.get(), " totalSize ", totalSize, " deviceSize = ", deviceSize);
    }

    //debug(name, " : bufferInfo->offset = ", bufferInfo->offset);

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(*device, bufferInfo->buffer->vk(device->deviceID), &memRequirements);

    auto reservedMemorySlot = reserveMemory(memRequirements, memoryPropertiesFlags);

    if (!reservedMemorySlot.first)
    {
        debug(name, " : Failed to space for MemoryBufferPools::reserveBuffer(", totalSize, ", ", alignment, ", ", bufferUsageFlags, ")");
        //throw Exception{"Error: Failed to allocate Buffer from MemoryBufferPool.", VK_ERROR_OUT_OF_DEVICE_MEMORY};
        return {};
    }

    //debug(name, " : Allocated new buffer, MemoryBufferPools::reserveBuffer(", totalSize, ", ", alignment, ", ", bufferUsageFlags, ") ");
    if (bufferInfo->buffer->bind(reservedMemorySlot.first, reservedMemorySlot.second) != VK_SUCCESS)
    {
        reservedMemorySlot.first->release(reservedMemorySlot.second, memRequirements.size);
        return {};
    }

    //if (!bufferInfo->buffer->full())
    {
        std::scoped_lock<std::mutex> lock(_mutex);
        //debug(name, "  inserting new Buffer into Context.bufferPools");
        bufferPools.push_back(bufferInfo->buffer);
    }

    return bufferInfo;
}

MemoryBufferPools::DeviceMemoryOffset MemoryBufferPools::reserveMemory(VkMemoryRequirements memRequirements, VkMemoryPropertyFlags memoryPropertiesFlags, void* pNextAllocInfo)
{
    VkDeviceSize totalSize = memRequirements.size;
    // vsg::info("MemoryBufferPools::reserveMemory() ", totalSize, ", device->availableMemory() = ", device->availableMemory());

    std::scoped_lock<std::mutex> lock(_mutex);

    ref_ptr<DeviceMemory> deviceMemory;
    MemorySlots::OptionalOffset reservedSlot(false, 0);

    // Pools can hold linear buffers and optimal tiling images side by side, so every slot is aligned
    // to bufferImageGranularity to satisfy the Vulkan granularity rule for adjacent resources.
    const VkDeviceSize granularity = device->getPhysicalDevice()->getProperties().limits.bufferImageGranularity;
    const VkDeviceSize alignment = std::max(memRequirements.alignment, granularity);

    for (auto& memoryPool : memoryPools)
    {
        // memoryTypeBits and property flags equality guarantees the pool's chosen memory type index
        // is also valid for the new resource.
        if (memoryPool->getMemoryRequirements().memoryTypeBits == memRequirements.memoryTypeBits &&
            memoryPool->getMemoryPropertyFlags() == memoryPropertiesFlags &&
            memoryPool->maximumAvailableSpace() >= totalSize)
        {
            reservedSlot = memoryPool->reserve(totalSize, alignment);
            if (reservedSlot.first)
            {
                deviceMemory = memoryPool;
                break;
            }
        }
    }

    if (!deviceMemory)
    {

        VkDeviceSize availableMemory = device->availableMemory(memoryPropertiesFlags, allocatedMemoryLimit);
        if (totalSize > availableMemory)
        {
            debug("MemoryBufferPools::reserveBuffer(", totalSize, ") insufficient memory ", availableMemory);
            return {};
        }

        VkDeviceSize deviceSize = std::max(totalSize, std::min(availableMemory, minimumDeviceMemorySize));

        if (deviceSize <= availableMemory)
        {
            // Allocate a pool sized block so subsequent resources suballocate from it rather than
            // each getting a dedicated vkAllocateMemory. Explicit dedicated allocations
            // (pNextAllocInfo) must keep their exact size.
            VkMemoryRequirements poolRequirements = memRequirements;
            if (!pNextAllocInfo) poolRequirements.size = deviceSize;

            try
            {
                deviceMemory = vsg::DeviceMemory::create(device, poolRequirements, memoryPropertiesFlags, pNextAllocInfo);
            }
            catch (...)
            {
                // info("Could not allocate vsg::DeviceMemory(..) memRequirements.size = ", memRequirements.size);
            }

            if (deviceMemory)
            {
                reservedSlot = deviceMemory->reserve(totalSize, alignment);
                // if (!deviceMemory->full())
                {
                    //debug("  inserting DeviceMemory into memoryPool ", deviceMemory.get());
                    memoryPools.push_back(deviceMemory);
                }
            }
        }

        // vsg::info(" MemoryBufferPools::reserveMemory(totalSize = ", totalSize, " availableSpace = ", availableSpace, ") deviceMemory = ", deviceMemory);

#if 0
        else if (throwOutOfDeviceMemoryException)
        {
            throw vsg::Exception{"MemoryBufferPools::reserve() out of memory", VK_ERROR_OUT_OF_DEVICE_MEMORY};
        }
#endif
    }

    if (!reservedSlot.first)
    {
        debug("MemoryBufferPools::reserveMemory(", totalSize, ") failed, insufficient memory available.");
        return {};
    }

    //debug("MemoryBufferPools::reserveMemory() allocated DeviceMemoryOffset(", deviceMemory, ", ", reservedSlot.second, ")");
    return MemoryBufferPools::DeviceMemoryOffset(deviceMemory, reservedSlot.second);
}

VkResult MemoryBufferPools::reserve(BufferInfo& bufferInfo, VkDeviceSize alignment, VkBufferUsageFlags bufferUsageFlags, VkSharingMode sharingMode, VkMemoryPropertyFlags memoryProperties)
{
    if (!bufferInfo.buffer)
    {
        auto newBufferInfo = reserveBuffer(bufferInfo.data->dataSize(), alignment, bufferUsageFlags, sharingMode, memoryProperties);
        if (!newBufferInfo) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
        bufferInfo.take(*newBufferInfo);
        return VK_SUCCESS;
    }

    auto& buffer = *bufferInfo.buffer;
    const auto deviceID = device->deviceID;
    if ((bufferUsageFlags & (VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) && bufferInfo.offset % alignment != 0)
        return VK_ERROR_INITIALIZATION_FAILED;
    if (buffer.getDeviceMemory(deviceID)) return VK_SUCCESS;

    // Keep the shared BufferInfo's offsets, and back its Buffer with local memory on this device.
    buffer.compile(device);
    auto requirements = buffer.getMemoryRequirements(deviceID);
    auto [memory, offset] = reserveMemory(requirements, memoryProperties);
    if (!memory) return VK_ERROR_OUT_OF_DEVICE_MEMORY;

    auto result = buffer.bind(memory, offset);
    if (result != VK_SUCCESS) memory->release(offset, requirements.size);
    return result;
}

VkResult MemoryBufferPools::reserve(const BufferInfoList& bufferInfos, VkDeviceSize alignment, VkBufferUsageFlags bufferUsageFlags, VkSharingMode sharingMode, VkMemoryPropertyFlags memoryProperties)
{
    for (auto& bufferInfo : bufferInfos)
    {
        auto result = reserve(*bufferInfo, alignment, bufferUsageFlags, sharingMode, memoryProperties);
        if (result != VK_SUCCESS) return result;
    }

    return VK_SUCCESS;
}

VkResult MemoryBufferPools::reserve(ResourceRequirements& requirements)
{
    return reserve(requirements, requirements.dataTransferHint);
}

VkResult MemoryBufferPools::reserve(ResourceRequirements& requirements, DataTransferHint dataTransferHint)
{
    //vsg::info("MemoryBufferPools::reserve(ResourceRequirements& requirements) { ");

    auto deviceID = device->deviceID;
    const auto& limits = device->getPhysicalDevice()->getProperties().limits;

    decltype(requirements.bufferInfos) failed_bufferInfos;
    decltype(requirements.imageInfos) failed_imageInfos;

    // allocate bufferInfos
    bool allocationSuccess = true;
    for (auto& [properties, bufferInfos] : requirements.bufferInfos)
    {
        VkDeviceSize alignment = 4;
        if ((properties.usageFlags & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != 0)
            alignment = limits.minUniformBufferOffsetAlignment;
        else if ((properties.usageFlags & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0)
            alignment = limits.minStorageBufferOffsetAlignment;

        const bool directUpload = dataTransferHint == COMPILE_TRAVERSAL_TRANSFER_DATA_AND_WAIT &&
                                  (properties.usageFlags & (VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT));
        VkMemoryPropertyFlags memoryPropertiesFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        if (directUpload) memoryPropertiesFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

        for (auto& bufferInfo : bufferInfos)
        {
            if (allocationSuccess)
            {
                auto result = reserve(*bufferInfo, alignment, properties.usageFlags, properties.sharingMode, memoryPropertiesFlags);
                if (result == VK_SUCCESS) continue;
                if (result != VK_ERROR_OUT_OF_DEVICE_MEMORY) return result;
                allocationSuccess = false;
            }

            if (bufferInfo->requiresAllocation(deviceID))
            {
                failed_bufferInfos[properties].insert(bufferInfo);
            }
        }
    }

    // allocate images
    for (auto& imageInfo : requirements.imageInfos)
    {
        if (imageInfo->imageView && imageInfo->imageView->image && imageInfo->imageView->image->getDeviceMemory(deviceID) == 0)
        {
            if (allocationSuccess)
            {
                auto image_result = imageInfo->imageView->image->compile(*this);
                if (image_result != VK_SUCCESS || imageInfo->imageView->image->getDeviceMemory(deviceID) == 0)
                {
                    debug("MemoryBufferPools::reserve() failed on ", imageInfo, ", data = ", imageInfo->imageView->image->data);
                    allocationSuccess = false;
                }
            }

            if (!allocationSuccess)
            {
                failed_imageInfos.insert(imageInfo);
            }
        }
    }

    // all required resources allocated
    if (allocationSuccess)
    {
        return VK_SUCCESS;
    }
    else
    {
        requirements.bufferInfos.swap(failed_bufferInfos);
        requirements.imageInfos.swap(failed_imageInfos);

        // LogOutput output;
        // report(output);

        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
}

VkDeviceSize MemoryBufferPools::releaseUnusedPools()
{
    std::scoped_lock<std::mutex> lock(_mutex);

    // release empty Buffers first so their DeviceMemory slots are returned before the memory pools are checked
    for (auto itr = bufferPools.begin(); itr != bufferPools.end();)
    {
        auto& buffer = *itr;
        if (buffer->totalReservedSize() == 0 && buffer->referenceCount() == 1)
        {
            itr = bufferPools.erase(itr);
        }
        else
        {
            ++itr;
        }
    }

    VkDeviceSize totalReleased = 0;
    for (auto itr = memoryPools.begin(); itr != memoryPools.end();)
    {
        auto& memoryPool = *itr;
        if (memoryPool->totalReservedSize() == 0 && memoryPool->referenceCount() == 1)
        {
            totalReleased += memoryPool->totalMemorySize();
            itr = memoryPools.erase(itr);
        }
        else
        {
            ++itr;
        }
    }

    return totalReleased;
}

void MemoryBufferPools::report(LogOutput& out) const
{
    out.enter("MemoryBufferPools::report(..)");
    for (const auto& memoryPool : memoryPools)
    {
        memoryPool->report(out);
    }
    out.leave();
}
