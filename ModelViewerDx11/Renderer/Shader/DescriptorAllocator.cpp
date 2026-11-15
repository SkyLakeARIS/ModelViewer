#include "DescriptorAllocator.h"
#include "DescriptorLayout.h"
#include "DescriptorSet.h"
#include "../VkHelper.h"
#include "../../Util/Macro.h"
#include "../Shader/Shader.h"

namespace renderer
{
    DescriptorAllocator::DescriptorAllocator(const VkDevice& device)
        : mDevice(device)
    {
    }

    DescriptorAllocator::~DescriptorAllocator()
    {
        for(auto& poolsIt : mDescriptorPools)
        {
            for(auto& poolInfo : poolsIt.second)
            {
                vkDestroyDescriptorPool(mDevice, poolInfo.Pool, nullptr);
                for(auto& setInfo : poolInfo.AllocatedSets)
                {
                    ASSERT(setInfo.bValid == false, "제대로 반납되지 않은 DescriptorSet이 존재합니다. poolIndex(%u), setIndex(%u)", setInfo.PoolIndex, setInfo.SetIndex);
                    delete setInfo.DescriptorSet;
                    setInfo.DescriptorSet = nullptr;
                }
                poolInfo.AllocatedSets.clear();
                std::vector<AllocationInfo>().swap(poolInfo.AllocatedSets);

                while(!poolInfo.FreeSets.empty())
                {
                    poolInfo.FreeSets.pop();
                }
            }
            poolsIt.second.clear();
            std::vector<PoolInfo>().swap(poolsIt.second);
        }
        mDescriptorPools.clear();

        mNowPoolIndices.clear();
    }

    bool DescriptorAllocator::AllocatePool(eLayoutType layoutType)
    {
        const std::vector<DescriptorInfo>& descriptorInfos = DescriptorLayout::GetDescriptorInfos(layoutType);
        std::vector<VkDescriptorPoolSize> poolSizes;
        poolSizes.reserve(descriptorInfos.size());
        const uint32_t frameInFlightCount = VkHelper::GetFrameInFlightCount();
        for (const auto& descriptorInfo : descriptorInfos)
        {
            const VkDescriptorPoolSize poolSize{ descriptorInfo.Type, descriptorInfo.Count * frameInFlightCount * sMaxDescriptorSetCount };
            poolSizes.push_back(poolSize);
        }

        VkDescriptorPoolCreateInfo descriptorPoolCreateInfo{};
        descriptorPoolCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        descriptorPoolCreateInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        descriptorPoolCreateInfo.maxSets = sMaxDescriptorSetCount * frameInFlightCount;
        descriptorPoolCreateInfo.pPoolSizes = poolSizes.data();
        descriptorPoolCreateInfo.poolSizeCount = poolSizes.size();
        VkDescriptorPool pool;
        const VkResult result = vkCreateDescriptorPool(mDevice, &descriptorPoolCreateInfo, nullptr, &pool);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "DescriptorAllocator 생성 실패. layoutHash(%u), poolSizeCount(%d)", layoutType, poolSizes.size());
            return false;
        }

        PoolInfo poolInfo{};
        poolInfo.AllocatedSets.reserve(sMaxDescriptorSetCount);
        poolInfo.AllocationCount = 0;
        poolInfo.Pool = pool;

        const auto& poolIt = mDescriptorPools.find(layoutType);
        if (poolIt == mDescriptorPools.end())
        {
            std::vector<PoolInfo> pools;
            pools.reserve(4);
            pools.push_back(poolInfo);
            mDescriptorPools.insert({ layoutType, std::move(pools) });
        }
        else
        {
            poolIt->second.push_back(poolInfo);
        }

        const auto& poolIndexIt = mNowPoolIndices.find(layoutType);
        if (poolIndexIt == mNowPoolIndices.end())
        {
            mNowPoolIndices.insert({ layoutType , 0 });
        }

        return true;
    }

    bool DescriptorAllocator::AllocateSet(eLayoutType layoutType, DescriptorSet** outDescriptorSet)
    {
        ASSERT(*outDescriptorSet == nullptr, "outDescriptorSet는 nullptr여야합니다.");

        auto poolIndexIt = mNowPoolIndices.find(layoutType);
        if (poolIndexIt == mNowPoolIndices.end())
        {
            ASSERT(false, "먼저 Pool을 할당해야 합니다. layoutHash(%u)", layoutType);
            return false;
        }
        const auto& poolIt = mDescriptorPools.find(layoutType);
 
        for(auto& poolInfo : poolIt->second)
        {
            if(poolInfo.FreeSets.empty() == false && poolInfo.AllocationCount < sMaxDescriptorSetCount)
            {
                const uint16_t setIndex = poolInfo.FreeSets.front();
                poolInfo.FreeSets.pop();
                ASSERT(poolInfo.AllocatedSets[setIndex].bValid == false, "DescriptorSet 재활용 오류. 사용되고 있는 DescriptorSet을 재사용하려 합니다.");
                poolInfo.AllocatedSets[setIndex].bValid = true;
                *outDescriptorSet = poolInfo.AllocatedSets[setIndex].DescriptorSet;
                ++poolInfo.AllocationCount;
                ASSERT(poolInfo.AllocationCount <= sMaxDescriptorSetCount, "DescriptorSet 재활용 오류. Pool의 상태가 올바르지 않습니다.");
                // TODO: 안전하게 반납할 때 OwnerInfo는 제거하고 다시 세팅해주기?
                return true;
            }
        }
        uint16_t nowPoolIndex = poolIndexIt->second;
        const uint32_t inFlightCount = VkHelper::GetFrameInFlightCount();
        std::vector<VkDescriptorSetLayout> descriptorSetLayouts(inFlightCount, DescriptorLayout::GetDescriptorSetLayout(layoutType));
        VkDescriptorSetAllocateInfo setAllocateInfo{};
        setAllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        setAllocateInfo.descriptorPool = poolIt->second[nowPoolIndex].Pool;
        setAllocateInfo.descriptorSetCount = descriptorSetLayouts.size();
        setAllocateInfo.pSetLayouts = descriptorSetLayouts.data();

        std::vector<VkDescriptorSet> descriptorSets(inFlightCount);
        VkResult result = vkAllocateDescriptorSets(mDevice, &setAllocateInfo, descriptorSets.data());
        if (result == VK_ERROR_OUT_OF_POOL_MEMORY || result == VK_ERROR_FRAGMENTED_POOL)
        {
            if (AllocatePool(layoutType) == false)
            {
                ASSERT(false, "Pool을 확장하지 못했습니다. layoutHash(%u)", layoutType);
                return false;
            }

            ++poolIndexIt->second;
            nowPoolIndex = poolIndexIt->second;

            setAllocateInfo.descriptorPool = poolIt->second[nowPoolIndex].Pool;
            result = vkAllocateDescriptorSets(mDevice, &setAllocateInfo, descriptorSets.data());
        }

        if (result != VK_SUCCESS)
        {
            ASSERT(false, "DescriptorSet 생성 실패.  result(%u)", result);
            return false;
        }

        const OwnerPoolInfo ownerInfo{ nowPoolIndex, static_cast<uint16_t>(poolIt->second[nowPoolIndex].AllocatedSets.size()),layoutType };
        *outDescriptorSet = new DescriptorSet(mDevice, descriptorSets, ownerInfo);
        if ((*outDescriptorSet)->Create() == false)
        {
            delete *outDescriptorSet;
            *outDescriptorSet = nullptr;
            ASSERT(false, "DescriptorSet 개체 초기화 실패.  result(%u)", result);
            return false;
        }

        ++poolIt->second[nowPoolIndex].AllocationCount;
        AllocationInfo allocationInfo{};
        allocationInfo.DescriptorSet = *outDescriptorSet;
        allocationInfo.PoolIndex = nowPoolIndex;
        allocationInfo.SetIndex = poolIt->second[nowPoolIndex].AllocatedSets.size();
        allocationInfo.bValid = true;
        poolIt->second[nowPoolIndex].AllocatedSets.push_back(allocationInfo);

        //const auto descriptorSetPoolIt = mDescriptorSetPools.find(layoutType);
        //if (descriptorSetPoolIt == mDescriptorSetPools.end())
        //{
        //    std::vector<DescriptorSet*> descriptorSetPools;
        //    descriptorSetPools.reserve(4);
        //    descriptorSetPools.push_back(*outDescriptorSet);
        //    mDescriptorSetPools.insert({ layoutType, std::move(descriptorSetPools) });
        //}
        //else
        //{
        //    descriptorSetPoolIt->second.push_back(*outDescriptorSet);
        //}
        return true;
    }

    void DescriptorAllocator::ReleaseSet(const DescriptorSet* const descriptorSet)
    {
        ASSERT(descriptorSet, "descriptorSet는 nullptr가 아니어야 합니다.");

        const eLayoutType layoutType = descriptorSet->GetLayoutType();

        auto poolIt = mDescriptorPools.find(layoutType);
        ASSERT(poolIt != mDescriptorPools.end(), "존재하지 않는 Pool에 대한 Set을 반환하려 합니다.");

        const uint16_t poolIndex = descriptorSet->GetOwnerPoolIndex();
        const uint16_t setIndex = descriptorSet->GetSetIndex();
        ASSERT(poolIt->second[poolIndex].AllocatedSets[setIndex].bValid, "유효하지 않은 상태 감지. DescriptorSet이 두 번 반납된 것 같습니다. poolIndex(%u), setIndex(%u)", poolIndex, setIndex);
        poolIt->second[poolIndex].AllocatedSets[setIndex].bValid = false;
        --poolIt->second[poolIndex].AllocationCount;

        poolIt->second[poolIndex].FreeSets.push(setIndex);
    }
}
