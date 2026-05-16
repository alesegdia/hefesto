from conan import ConanFile


class HefestoConan(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"

    def requirements(self):
        self.requires("glfw/3.4")
        self.requires("vk-bootstrap/1.3.296")
        self.requires("vulkan-headers/1.3.296.0", override=True)
        self.requires("vulkan-loader/1.3.290.0")
        self.requires("vulkan-memory-allocator/3.3.0")
        self.requires("imgui/1.92.7")
        self.requires("stb/cci.20230920")

    def configure(self):
        self.options["glfw"].shared = False
