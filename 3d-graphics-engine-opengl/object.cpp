#include <iostream>
#include "object.h"
#include "lod.h"

void Object::update()
{
	if (!matrixDirty)
		return;

	modelMatrix = glm::mat4(1.0f);

	modelMatrix = glm::translate(modelMatrix, position);
	modelMatrix = glm::rotate(modelMatrix, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
	modelMatrix = glm::rotate(modelMatrix, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
	modelMatrix = glm::rotate(modelMatrix, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
	modelMatrix = glm::scale(modelMatrix, scale);

	matrixDirty = false;
}

float Object::calculateScreenSize(const glm::vec3& cameraPosition, float verticalFovDegrees, float viewportHeight) const
{
    if (objData.vertices.empty() || viewportHeight <= 0.0f || verticalFovDegrees <= 0.0f)
        return 0.0f;

    glm::vec3 worldMin = glm::vec3(modelMatrix * glm::vec4(objData.vertices[0], 1.0f));
    glm::vec3 worldMax = worldMin;

    for (size_t i = 1; i < objData.vertices.size(); ++i)
    {
        glm::vec3 worldVertex = glm::vec3(modelMatrix * glm::vec4(objData.vertices[i], 1.0f));
        worldMin = glm::min(worldMin, worldVertex);
        worldMax = glm::max(worldMax, worldVertex);
    }

    glm::vec3 worldCenter = (worldMin + worldMax) * 0.5f;
    float radius = glm::length((worldMax - worldMin) * 0.5f);

    float distanceToCenter = glm::length(worldCenter - cameraPosition);
    if (radius <= 0.0f || distanceToCenter <= radius)
        return 1.0f;

    float angularRadius = std::asin(glm::clamp(radius / distanceToCenter, 0.0f, 1.0f));
    float halfVerticalFov = glm::radians(verticalFovDegrees) * 0.5f;
    float projectedScreenSize = std::tan(angularRadius) / std::tan(halfVerticalFov);

    float projectedPixelHeight = projectedScreenSize * viewportHeight;
    return glm::clamp(projectedPixelHeight / viewportHeight, 0.0f, 1.0f);
}

int Object::getLODLevel(float screenSize) const
{
    if (lodMeshes.empty())
        return -1;

    for (size_t i = 1; i < lodMeshes.size(); ++i)
    {
        if (screenSize > lodMeshes[i].screenSizeThreshold)
            return i - 1;
    }

    return lodMeshes.size() - 1;
}

Object::Object(ObjData objData) : objData(objData), position(0.0f), rotation(0.0f), scale(1.0f)
{
    std::vector<float> reductionSteps = { 0.0f, 0.4f};
	std::vector<float> screenSizeThresholds = { 0.3f};

	SimObject simObject = createSimObject(objData);
	for (size_t i = 0; i < reductionSteps.size(); ++i)
	{
		float reduction = reductionSteps[i];
		std::cout << "Creating LOD level " << i << " with reduction: " << reduction << "\n";
		SimObject simplifiedSimObject = simplifyObject(simObject, reduction);
		ObjData simplifiedObjData = convertSimObjectToObjData(simplifiedSimObject, objData);
		std::cout << "Generating meshes for LOD level " << i << " with " << simplifiedObjData.vertices.size() << " vertices and " << simplifiedObjData.faces.size() << " faces.\n";
		std::vector<Mesh> meshes = generateMeshesFromObject(simplifiedObjData);
		float screenSizeThreshold = i == 0 ? 1.0f : screenSizeThresholds[i - 1];
		lodMeshes.emplace_back(std::move(meshes), screenSizeThreshold);
	}
}

void Mesh::createBuffers(std::vector<glm::vec3> vertices, std::vector<glm::vec3> uvs, std::vector<glm::vec3> normals, std::vector<glm::vec3> tangents, std::vector<glm::vec3> bitangents)
{
	vertexCount = static_cast<GLsizei>(vertices.size());

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    glGenBuffers(1, &vertexVBO);
    glBindBuffer(GL_ARRAY_BUFFER, vertexVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(glm::vec3),
        vertices.data(),
        GL_STATIC_DRAW
    );

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, 0, nullptr
    );

    if (!uvs.empty())
    {
        glGenBuffers(1, &uvVBO);
        glBindBuffer(GL_ARRAY_BUFFER, uvVBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            uvs.size() * sizeof(glm::vec2),
            uvs.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            1, 2, GL_FLOAT, GL_FALSE, 0, nullptr
        );
    }

    if (!normals.empty())
    {
        glGenBuffers(1, &normalVBO);
        glBindBuffer(GL_ARRAY_BUFFER, normalVBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            normals.size() * sizeof(glm::vec3),
            normals.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(2);
        glVertexAttribPointer(
            2, 3, GL_FLOAT, GL_FALSE, 0, nullptr
        );
    }

    if (!tangents.empty())
    {
        glGenBuffers(1, &tangentVBO);
        glBindBuffer(GL_ARRAY_BUFFER, tangentVBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            tangents.size() * sizeof(glm::vec3),
            tangents.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(3);
        glVertexAttribPointer(
            3, 3, GL_FLOAT, GL_FALSE, 0, nullptr
        );
    }

    if (!bitangents.empty())
    {
        glGenBuffers(1, &bitangentVBO);
        glBindBuffer(GL_ARRAY_BUFFER, bitangentVBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            bitangents.size() * sizeof(glm::vec3),
            bitangents.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(4);
        glVertexAttribPointer(
            4, 3, GL_FLOAT, GL_FALSE, 0, nullptr
        );
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Mesh::draw() const
{
	glBindVertexArray(VAO);
	glDrawArrays(GL_TRIANGLES, 0, vertexCount);
	glBindVertexArray(0);
}

std::vector<Mesh> generateMeshesFromObject(ObjData objData)
{
    std::vector<Mesh> meshes;
    const std::vector<Material>& materials = objData.materials;

    size_t materialCount = std::max<size_t>(1, materials.size());

    std::vector<std::vector<glm::vec3>> flatVerticesPerMaterial(materialCount);
    std::vector<std::vector<glm::vec2>> flatUVsPerMaterial(materialCount);
    std::vector<std::vector<glm::vec3>> flatNormalsPerMaterial(materialCount);
    std::vector<std::vector<glm::vec3>> flatTangentsPerMaterial(materialCount);
    std::vector<std::vector<glm::vec3>> flatBitangentsPerMaterial(materialCount);

    // Per materiaal de vertices verzamelen
    for (const auto& face : objData.faces)
    {
        int materialIndex = face.materialIndex >= 0 ? face.materialIndex : 0;

        if (materialIndex >= static_cast<int>(materialCount))
            materialIndex = 0;

        for (size_t i = 0; i < face.vertexIndices.size(); ++i)
        {
            flatVerticesPerMaterial[materialIndex].push_back(objData.vertices[face.vertexIndices[i]]);

            if (!objData.textureCoords.empty() && !face.textureCoordIndices.empty())
                flatUVsPerMaterial[materialIndex].push_back(objData.textureCoords[face.textureCoordIndices[i]]);
            else
                flatUVsPerMaterial[materialIndex].push_back(glm::vec2{ 0.0f, 0.0f });

            if (!objData.normals.empty() && !face.normalIndices.empty())
                flatNormalsPerMaterial[materialIndex].push_back(objData.normals[face.normalIndices[i]]);
            else
                flatNormalsPerMaterial[materialIndex].push_back(glm::vec3{ 0.0f });

            flatTangentsPerMaterial[materialIndex].push_back(face.tangents[i]);
            flatBitangentsPerMaterial[materialIndex].push_back(face.bitangents[i]);
        }
    }

    // Per materiaal een Mesh aanmaken
    for (size_t m = 0; m < materialCount; ++m)
    {
        if (flatVerticesPerMaterial[m].empty())
            continue;

        Mesh mesh;

        mesh.vertexCount = static_cast<GLsizei>(flatVerticesPerMaterial[m].size());

        // VAO aanmaken
        glGenVertexArrays(1, &mesh.VAO);
        glBindVertexArray(mesh.VAO);

        // Vertex positions
        glGenBuffers(1, &mesh.vertexVBO);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexVBO);
        glBufferData(
            GL_ARRAY_BUFFER,
            flatVerticesPerMaterial[m].size() * sizeof(glm::vec3),
            flatVerticesPerMaterial[m].data(),
            GL_STATIC_DRAW
        );
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);

        // UVs
        if (!flatUVsPerMaterial[m].empty())
        {
            glGenBuffers(1, &mesh.uvVBO);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.uvVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                flatUVsPerMaterial[m].size() * sizeof(glm::vec2),
                flatUVsPerMaterial[m].data(),
                GL_STATIC_DRAW
            );
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, (void*)0);
        }

        // Normals
        if (!flatNormalsPerMaterial[m].empty())
        {
            glGenBuffers(1, &mesh.normalVBO);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.normalVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                flatNormalsPerMaterial[m].size() * sizeof(glm::vec3),
                flatNormalsPerMaterial[m].data(),
                GL_STATIC_DRAW
            );
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
        }

        // Tangents
        if (!flatTangentsPerMaterial[m].empty())
        {
            glGenBuffers(1, &mesh.tangentVBO);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.tangentVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                flatTangentsPerMaterial[m].size() * sizeof(glm::vec3),
                flatTangentsPerMaterial[m].data(),
                GL_STATIC_DRAW
            );
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
        }

        // Bitangents
        if (!flatBitangentsPerMaterial[m].empty())
        {
            glGenBuffers(1, &mesh.bitangentVBO);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.bitangentVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                flatBitangentsPerMaterial[m].size() * sizeof(glm::vec3),
                flatBitangentsPerMaterial[m].data(),
                GL_STATIC_DRAW
            );
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, 0, (void*)0);
        }

        // Material properties
        if (m < materials.size())
        {
            mesh.ka = materials[m].ambientColor;
            mesh.kd = materials[m].diffuseColor;
            mesh.ks = materials[m].specularColor;
            mesh.ns = materials[m].shininess > 0.0f ? materials[m].shininess : 32.0f;
        }
        else
        {
            mesh.ka = glm::vec3{ 1.0f };
            mesh.kd = glm::vec3{ 1.0f };
            mesh.ks = glm::vec3{ 1.0f };
            mesh.ns = 48.0f;
        }

        // Diffuse texture aanmaken
        glGenTextures(1, &mesh.diffuseTexture);
        glBindTexture(GL_TEXTURE_2D, mesh.diffuseTexture);

        if (m < materials.size() && !materials[m].diffuseTexture.isEmpty())
        {
            const Texture& tex = materials[m].diffuseTexture;

			GLenum internalFormat = tex.format == TextureFormat::BC7_SRGB
				? GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM
				: GL_COMPRESSED_RGBA_BPTC_UNORM;
			for (int level = 0; level < static_cast<int>(tex.mipLevels.size()); ++level)
			{
				glCompressedTexImage2D(GL_TEXTURE_2D, level, internalFormat,
					std::max(1, tex.width >> level), std::max(1, tex.height >> level), 0,
					static_cast<GLsizei>(tex.mipLevels[level].size()), tex.mipLevels[level].data());
			}
        }
        else
        {
            unsigned char white[4] = { 255, 255, 255, 255 };

            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA,
                1, 1, 0,
                GL_RGBA, GL_UNSIGNED_BYTE,
                white
            );
        }

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

        // Heightmap texture aanmaken
        glGenTextures(1, &mesh.heightMapTexture);
        glBindTexture(GL_TEXTURE_2D, mesh.heightMapTexture);

        if (m < materials.size() && !materials[m].bumpTexture.isEmpty())
        {
            const Texture& tex = materials[m].bumpTexture;

			GLenum internalFormat = tex.format == TextureFormat::BC7_SRGB
				? GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM
				: GL_COMPRESSED_RGBA_BPTC_UNORM;
			for (int level = 0; level < static_cast<int>(tex.mipLevels.size()); ++level)
			{
				glCompressedTexImage2D(GL_TEXTURE_2D, level, internalFormat,
					std::max(1, tex.width >> level), std::max(1, tex.height >> level), 0,
					static_cast<GLsizei>(tex.mipLevels[level].size()), tex.mipLevels[level].data());
			}
        }
        else
        {
            unsigned char white[4] = { 255, 255, 255, 255 };

            glTexImage2D(
                GL_TEXTURE_2D, 0, GL_RGBA,
                1, 1, 0,
                GL_RGBA, GL_UNSIGNED_BYTE,
                white
            );
        }

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

        std::cout << "Mesh aangemaakt met VAO id: "
            << mesh.VAO << "\n";

        meshes.push_back(std::move(mesh));
    }

    // VAO loskoppelen
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    return meshes;
}

LODMesh::LODMesh(std::vector<Mesh> meshes, float screenSizeThreshold) : meshes(std::move(meshes)), screenSizeThreshold(screenSizeThreshold)
{}