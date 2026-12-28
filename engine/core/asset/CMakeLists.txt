
target_sources(CorvoriumEngine
        PUBLIC FILE_SET asset_interface TYPE CXX_MODULES FILES

        Asset.cppm
        AssetTypes.cppm
        Geometry.cppm
        Material.cppm

        import/ImportUtils.cppm
        import/GLTF.cppm
        import/Image.cppm
        import/private/Image.cppm
)

target_link_libraries(CorvoriumEngine PRIVATE
        EASTL
        stb
        mimalloc
        fastgltf::module
)
