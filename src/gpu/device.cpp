#include "device.hpp"

#include "instance.hpp"
#include "surface.hpp"

#include "core/types.hpp"

#include <volk.h>
#include <scope_guard.hpp>
#include <stdlib.h>

namespace olivia::gpu
{
	struct QueueFamilyIndices
	{
		uint32_t graphics;
		uint32_t present;
	};

	struct PhysicalDevice
	{
		VkPhysicalDevice handle;
		QueueFamilyIndices qf_indices;
	};

	struct Device_T
	{
		PhysicalDevice physical_device;

		VkDevice handle;
		VkQueue graphics_queue;
	};

} // namespace olivia

namespace olivia::gpu::device
{
	namespace
	{
		Result physical_device_get_required_family_properties(VkSurfaceKHR surface, PhysicalDevice* physical_device)
		{
			uint32_t qfp_count = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device->handle, &qfp_count, nullptr);

			auto qfp_array = static_cast<VkQueueFamilyProperties*>(calloc(qfp_count, sizeof(VkQueueFamilyProperties)));
			if (!qfp_array)
				return Error;

			auto sg_qfp = sg::make_scope_guard([qfp_array]() noexcept { free(qfp_array); });
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device->handle, &qfp_count, qfp_array);

			bool found = false;
			QueueFamilyIndices qf_idx{};

			for (uint32_t i = 0; i < qfp_count; i++)
			{
				auto qfp = qfp_array[i];

				if (!(qfp.queueFlags & VK_QUEUE_GRAPHICS_BIT))
					continue;

				if (surface)
				{
					VkBool32 supported = VK_FALSE;

					if (vkGetPhysicalDeviceSurfaceSupportKHR(physical_device->handle, i, surface, &supported) != VK_SUCCESS)
						continue;

					if (!supported)
						continue;

					qf_idx.present = i;
				}

				qf_idx.graphics = i;
				found = true;
				break;
			}

			if (!found)
				return Error;

			physical_device->qf_indices = qf_idx;
			return Success;
		}

		uint32_t physical_device_check_requirements(PhysicalDevice* physical_device)
		{
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties(physical_device->handle, &properties);

			// hard requirements

			if (properties.apiVersion < VK_API_VERSION_1_3)
				return 0;

			// soft preferences

			uint32_t score = 0;

			switch (properties.deviceType)
			{
			case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
				score += 50000;
				break;
			case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
				score += 100000;
				break;
			default:
				score += 10000;
			}

			score += properties.limits.maxImageDimension2D;

			return score;
		}

		Result select_physical_device(VkInstance instance, VkSurfaceKHR surface, PhysicalDevice* physical_device)
		{
			uint32_t pd_count = 0;
			if (vkEnumeratePhysicalDevices(instance, &pd_count, nullptr) != VK_SUCCESS)
				return Error;

			auto pds = static_cast<VkPhysicalDevice*>(calloc(pd_count, sizeof(VkPhysicalDevice)));

			if (!pds)
				return Error;

			auto sg_pds = sg::make_scope_guard([pds]() noexcept { free(pds); });

			if (vkEnumeratePhysicalDevices(instance, &pd_count, pds) != VK_SUCCESS)
				return Error;

			bool selected = false;
			uint32_t best_score = 0;
			PhysicalDevice selected_pd{};

			for (uint32_t i = 0; i < pd_count; i++)
			{
				PhysicalDevice pd = {.handle = pds[i], .qf_indices = {}};

				auto score = physical_device_check_requirements(&pd);
				if (score == 0)
					continue;

				if (physical_device_get_required_family_properties(surface, &pd) != Success)
					continue;

				if (score > best_score)
				{
					best_score = score;
					selected_pd = pd;
					continue;
				}
			}

			if (best_score == 0)
				return Error;

			*physical_device = selected_pd;
			return Success;
		}

		Result create_logical_device(Device device)
		{
			PhysicalDevice* pd = &device->physical_device;

			const float priority{1.0f};

			VkDeviceQueueCreateInfo queue_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
												.queueFamilyIndex = pd->qf_indices.graphics,
												.queueCount = 1,
												.pQueuePriorities = &priority};

			const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

			VkDeviceCreateInfo device_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
											.queueCreateInfoCount = 1,
											.pQueueCreateInfos = &queue_ci,
											.enabledExtensionCount = 1,
											.ppEnabledExtensionNames = extensions};

			if (vkCreateDevice(pd->handle, &device_ci, nullptr, &device->handle) != VK_SUCCESS)
				return Error;

			vkGetDeviceQueue(device->handle, pd->qf_indices.graphics, 0, &device->graphics_queue);

			return Success;
		}

	} // namespace

	Result create(Instance instance, const DeviceCreateInfo& create_info, Device* device)
	{
		if (!instance || !device)
			return Error;

		if (create_info.check_presentation && !create_info.window)
			return Error;

		auto dvc = static_cast<Device>(calloc(1, sizeof(Device_T)));

		if (!dvc)
			return Error;

		auto sg_alloc = sg::make_scope_guard([dvc]() noexcept { free(dvc); });

		auto inst_handle = static_cast<VkInstance>(instance::get_handle(instance));

		Surface surface = nullptr;
		if (create_info.check_presentation)
		{
			auto surf_ret = surface::create(create_info.window, instance, &surface);
			if (surf_ret != Success)
				return Error;
		}

		auto surf_handle = surface ? static_cast<VkSurfaceKHR>(surface::get_handle(surface)) : nullptr;

		auto phys_ret = select_physical_device(inst_handle, surf_handle, &dvc->physical_device);
		if (phys_ret != Success)
			return phys_ret;

		surface::destroy(surface);

		auto dvc_ret = create_logical_device(dvc);
		if (dvc_ret != Success)
			return dvc_ret;

		*device = dvc;

		sg_alloc.dismiss();
		return Success;
	}

	void destroy(Device device)
	{
		vkDestroyDevice(device->handle, nullptr);
	}

} // namespace olivia::gpu::device
