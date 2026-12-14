#include "lod.h"
#include<algorithm>
#include <queue>
#include <iostream>

SimObject createSimObject(const ObjData& objData)
{
	SimObject simObject;
	simObject.vertices.resize(objData.vertices.size());
	for (size_t i = 0; i < objData.vertices.size(); ++i)
	{
		simObject.vertices[i].position = objData.vertices[i];
		simObject.vertices[i].quadric = glm::mat4(0.0f);
	}

	simObject.faces = objData.faces;

	for (size_t i = 0; i < objData.faces.size(); ++i)
	{
		const ObjFace& face = objData.faces[i];

		for (size_t j = 0; j < 3; ++j)
		{
			int current = face.vertexIndices[j];
			int next = face.vertexIndices[(j + 1) % 3];
			int previous = face.vertexIndices[(j + 2) % 3];

			simObject.vertices[current].connectedFaces.push_back(static_cast<int>(i));
				
			simObject.vertices[current].connectedVertices.push_back(next);
			simObject.vertices[current].connectedVertices.push_back(previous);
		}
	}

	for (SimVertex& vertex : simObject.vertices)
	{
		std::sort(vertex.connectedVertices.begin(), vertex.connectedVertices.end());
		vertex.connectedVertices.erase(std::unique(vertex.connectedVertices.begin(), vertex.connectedVertices.end()), vertex.connectedVertices.end());

		std::sort(vertex.connectedFaces.begin(), vertex.connectedFaces.end());
		vertex.connectedFaces.erase(std::unique(vertex.connectedFaces.begin(), vertex.connectedFaces.end()), vertex.connectedFaces.end());
	}

	for (const ObjFace& face : objData.faces)
	{
		glm::vec3 v0 = simObject.vertices[face.vertexIndices[0]].position;
		glm::vec3 v1 = simObject.vertices[face.vertexIndices[1]].position;
		glm::vec3 v2 = simObject.vertices[face.vertexIndices[2]].position;

		glm::vec3 normal = glm::normalize(glm::cross(v1 - v0, v2 - v0));
		float d = -glm::dot(normal, v0);

		glm::vec4 plane(normal, d);
		glm::mat4 kp = glm::outerProduct(plane, plane);

		for (int vertexIndex : face.vertexIndices)
		{
			simObject.vertices[vertexIndex].quadric += kp;
		}
	}

	return simObject;
}

void rebuildLocalConnectivity(SimObject& simObject, const std::vector<uint32_t>& affectedFaces, const std::vector<uint32_t>& affectedVertices)
{
	for (uint32_t vertexIndex : affectedVertices)
	{
		SimVertex& vertex = simObject.vertices[vertexIndex];
		vertex.connectedFaces.erase(std::remove_if(vertex.connectedFaces.begin(), vertex.connectedFaces.end(), [&](int faceIndex) {
			return std::binary_search(affectedFaces.begin(), affectedFaces.end(), static_cast<uint32_t>(faceIndex));
		}), vertex.connectedFaces.end());

		for (uint32_t faceIndex : affectedFaces)
		{
			const ObjFace& face = simObject.faces[faceIndex];
			if (face.vertexIndices.size() >= 3 &&
				face.vertexIndices[0] != face.vertexIndices[1] &&
				face.vertexIndices[1] != face.vertexIndices[2] &&
				face.vertexIndices[2] != face.vertexIndices[0] &&
				(std::find(face.vertexIndices.begin(), face.vertexIndices.begin() + 3, static_cast<int>(vertexIndex)) != face.vertexIndices.begin() + 3))
				vertex.connectedFaces.push_back(static_cast<int>(faceIndex));
		}

		vertex.connectedVertices.clear();
		for (int faceIndex : vertex.connectedFaces)
		{
			const ObjFace& face = simObject.faces[faceIndex];
			for (int faceVertex : face.vertexIndices)
			{
				if (faceVertex != static_cast<int>(vertexIndex))
					vertex.connectedVertices.push_back(static_cast<uint32_t>(faceVertex));
			}
		}

		std::sort(vertex.connectedVertices.begin(), vertex.connectedVertices.end());
		vertex.connectedVertices.erase(std::unique(vertex.connectedVertices.begin(), vertex.connectedVertices.end()), vertex.connectedVertices.end());
		std::sort(vertex.connectedFaces.begin(), vertex.connectedFaces.end());
		vertex.connectedFaces.erase(std::unique(vertex.connectedFaces.begin(), vertex.connectedFaces.end()), vertex.connectedFaces.end());
	}
}

bool isValidEdgeCollapse(const SimObject& simObject, const SimEdge& edge)
{
	if (edge.v1 >= simObject.vertices.size() || edge.v2 >= simObject.vertices.size())
		return false;

	const SimVertex& v1 = simObject.vertices[edge.v1];
	std::vector<int> affectedFaces = v1.connectedFaces;
	affectedFaces.insert(affectedFaces.end(), simObject.vertices[edge.v2].connectedFaces.begin(), simObject.vertices[edge.v2].connectedFaces.end());
	std::sort(affectedFaces.begin(), affectedFaces.end());
	affectedFaces.erase(std::unique(affectedFaces.begin(), affectedFaces.end()), affectedFaces.end());
	int edgeFaceCount = 0;

	for (int faceIndex : affectedFaces)
	{
		if (faceIndex < 0 || faceIndex >= static_cast<int>(simObject.faces.size()))
			return false;

		const ObjFace& face = simObject.faces[faceIndex];
		if (face.vertexIndices.size() < 3)
			return false;

		bool containsV1 = std::find(face.vertexIndices.begin(), face.vertexIndices.begin() + 3, static_cast<int>(edge.v1)) != face.vertexIndices.begin() + 3;
		bool containsV2 = std::find(face.vertexIndices.begin(), face.vertexIndices.begin() + 3, static_cast<int>(edge.v2)) != face.vertexIndices.begin() + 3;
		if (containsV1 && containsV2)
			++edgeFaceCount;
	}

	if (edgeFaceCount == 0 || edgeFaceCount > 2)
		return false;

	for (int faceIndex : affectedFaces)
	{
		const ObjFace& face = simObject.faces[faceIndex];
		glm::vec3 oldPositions[3];
		glm::vec3 newPositions[3];

		for (size_t i = 0; i < 3; ++i)
		{
			int vertexIndex = face.vertexIndices[i];
			if (vertexIndex < 0 || vertexIndex >= static_cast<int>(simObject.vertices.size()))
				return false;

			oldPositions[i] = simObject.vertices[vertexIndex].position;
			newPositions[i] = vertexIndex == static_cast<int>(edge.v1) || vertexIndex == static_cast<int>(edge.v2)
				? edge.optimalPosition
				: oldPositions[i];
		}

		glm::vec3 oldNormal = glm::cross(oldPositions[1] - oldPositions[0], oldPositions[2] - oldPositions[0]);
		glm::vec3 newNormal = glm::cross(newPositions[1] - newPositions[0], newPositions[2] - newPositions[0]);

		if (glm::dot(newNormal, newNormal) <= 1E-12f)
		{
			bool removesFace = false;
			for (size_t i = 0; i < 3; ++i)
			{
				for (size_t j = i + 1; j < 3; ++j)
				{
					if ((face.vertexIndices[i] == static_cast<int>(edge.v1) && face.vertexIndices[j] == static_cast<int>(edge.v2)) ||
						(face.vertexIndices[i] == static_cast<int>(edge.v2) && face.vertexIndices[j] == static_cast<int>(edge.v1)))
					{
						removesFace = true;
					}
				}
			}

			if (!removesFace)
				return false;

			continue;
		}

		if (glm::dot(oldNormal, newNormal) <= 0.0f)
			return false;
	}

	return true;
}

bool edgeComparator(const SimEdge& a, const SimEdge& b)
{
	return a.error > b.error;
}

void calculatePositionAndError(const SimObject& simObject, const std::vector<uint32_t>& vertices, std::priority_queue<SimEdge, std::vector<SimEdge>, decltype(&edgeComparator)>& edges)
{
	for (uint32_t v1 : vertices)
	{
		if (simObject.vertices[v1].deleted)
			continue;

		for (uint32_t v2 : simObject.vertices[v1].connectedVertices)
		{
			if (simObject.vertices[v2].deleted || v1 >= v2)
				continue;

			SimEdge edge{};
			edge.v1 = v1;
			edge.v2 = v2;
			edge.version1 = simObject.vertices[v1].version;
			edge.version2 = simObject.vertices[v2].version;
			edge.error = std::numeric_limits<float>::max();

			glm::mat4 q = simObject.vertices[v1].quadric + simObject.vertices[v2].quadric;

			glm::mat3 A(q[0], q[1], q[2]);
			glm::vec3 b(q[3]);

			if (std::abs(glm::determinant(A)) > 1e-8f)
			{
				edge.optimalPosition = -(glm::inverse(A) * b);

				glm::vec4 p(edge.optimalPosition, 1.0f);
				edge.error = glm::dot(p, q * p);
			}
			else
			{
				for (int check = 0; check < 5; ++check)
				{
					glm::vec3 candidate = glm::mix(simObject.vertices[v1].position, simObject.vertices[v2].position, check / 4.0f);

					glm::vec4 p(candidate, 1.0f);
					float error = glm::dot(p, q * p);

					if (error < edge.error)
					{
						edge.error = error;
						edge.optimalPosition = candidate;
					}
				}
			}

			edges.emplace(edge);
		}
	}
}

SimObject simplifyObject(SimObject simObject, float targetReduction)
{
	if (targetReduction == 1E-8f)
		return simObject;
	size_t activeFaceCount = simObject.faces.size();
	size_t targetFaceCount = static_cast<size_t>(activeFaceCount * (1.0f - targetReduction));

	std::priority_queue<SimEdge, std::vector<SimEdge>, decltype(&edgeComparator)> edges(edgeComparator);

	std::vector<uint32_t> vertexIndices(simObject.vertices.size());
	for (uint32_t i = 0; i < vertexIndices.size(); ++i) vertexIndices[i] = i;
	calculatePositionAndError(simObject, vertexIndices, edges);
	std::vector<uint32_t> affectedVertices;
	std::vector<uint32_t> affectedFaces;
	affectedVertices.reserve(64);
	affectedFaces.reserve(32);

	while (activeFaceCount > targetFaceCount)
	{
		std::cout << "Active faces: " << activeFaceCount << ", Target faces: " << targetFaceCount << ", Edges in queue: " << edges.size() << "\r" << std::flush;

		if (edges.empty())
			break;

		SimEdge bestEdge = edges.top();
		edges.pop();

		SimVertex& v1 = simObject.vertices[bestEdge.v1];
		SimVertex& v2 = simObject.vertices[bestEdge.v2];

		if (v1.deleted || v2.deleted || v1.version != bestEdge.version1 || v2.version != bestEdge.version2)
			continue;

		if (!isValidEdgeCollapse(simObject, bestEdge))
			continue;
		
		affectedVertices.clear();
		affectedFaces.clear();
		affectedVertices.insert(affectedVertices.end(), v1.connectedVertices.begin(), v1.connectedVertices.end());
		affectedVertices.insert(affectedVertices.end(), v2.connectedVertices.begin(), v2.connectedVertices.end());
		affectedFaces.insert(affectedFaces.end(), v1.connectedFaces.begin(), v1.connectedFaces.end());
		affectedFaces.insert(affectedFaces.end(), v2.connectedFaces.begin(), v2.connectedFaces.end());
		for (uint32_t faceIndex : affectedFaces)
		{
			for (int vertexIndex : simObject.faces[faceIndex].vertexIndices)
				affectedVertices.push_back(static_cast<uint32_t>(vertexIndex));
		}
		std::sort(affectedFaces.begin(), affectedFaces.end());
		affectedFaces.erase(std::unique(affectedFaces.begin(), affectedFaces.end()), affectedFaces.end());
		std::sort(affectedVertices.begin(), affectedVertices.end());
		affectedVertices.erase(std::unique(affectedVertices.begin(), affectedVertices.end()), affectedVertices.end());

		v1.position = bestEdge.optimalPosition;
		v1.quadric += v2.quadric;

		for (uint32_t faceIndex : affectedFaces)
		{
			ObjFace& face = simObject.faces[faceIndex];
			for (int& vertexIndex : face.vertexIndices)
			{
				if (vertexIndex == bestEdge.v2)
					vertexIndex = bestEdge.v1;
			}
		}

		for (uint32_t faceIndex : affectedFaces)
		{
			const ObjFace& face = simObject.faces[faceIndex];
			if (face.vertexIndices[0] == face.vertexIndices[1] ||
				face.vertexIndices[1] == face.vertexIndices[2] ||
				face.vertexIndices[2] == face.vertexIndices[0])
				--activeFaceCount;
		}

		v1.version++;
		v2.deleted = true;

		rebuildLocalConnectivity(simObject, affectedFaces, affectedVertices);
		calculatePositionAndError(simObject, affectedVertices, edges);
	}

	simObject.faces.erase(std::remove_if(simObject.faces.begin(), simObject.faces.end(), [](const ObjFace& face) {
		return face.vertexIndices[0] == face.vertexIndices[1] ||
			face.vertexIndices[1] == face.vertexIndices[2] ||
			face.vertexIndices[2] == face.vertexIndices[0]; }), simObject.faces.end());

	return simObject;
}

ObjData convertSimObjectToObjData(const SimObject& simObj, const ObjData& originalTemplate)
{
	ObjData newObjData;
	newObjData.materials = originalTemplate.materials;
	newObjData.textureCoords = originalTemplate.textureCoords;

	std::vector<int> oldToNew(simObj.vertices.size(), -1);
	int newIndex = 0;

	for (size_t i = 0; i < simObj.vertices.size(); ++i)
	{
		if (!simObj.vertices[i].deleted)
		{
			oldToNew[i] = newIndex++;
			newObjData.vertices.push_back(simObj.vertices[i].position);
		}
	}
	newObjData.normals.resize(newObjData.vertices.size(), glm::vec3(0.0f));

	for (const auto& face : simObj.faces)
	{
		if (face.vertexIndices.size() < 3)
			continue;

		const int sourceV0 = face.vertexIndices[0];
		const int sourceV1 = face.vertexIndices[1];
		const int sourceV2 = face.vertexIndices[2];

		if (sourceV0 < 0 || sourceV1 < 0 || sourceV2 < 0 || sourceV0 >= static_cast<int>(oldToNew.size()) || sourceV1 >= static_cast<int>(oldToNew.size()) || sourceV2 >= static_cast<int>(oldToNew.size()))
			continue;

		int v0 = oldToNew[sourceV0];
		int v1 = oldToNew[sourceV1];
		int v2 = oldToNew[sourceV2];

		if (v0 == -1 || v1 == -1 || v2 == -1 || v0 == v1 || v1 == v2 || v2 == v0)
			continue;

		ObjFace newFace;

		newFace.vertexIndices = { v0, v1, v2 };
		newFace.materialIndex = face.materialIndex;

		bool validTextureCoordinates = face.textureCoordIndices.size() >= 3;
		if (validTextureCoordinates)
		{
			for (size_t i = 0; i < 3; ++i)
			{
				int textureCoordinateIndex = face.textureCoordIndices[i];
				if (textureCoordinateIndex < 0 || textureCoordinateIndex >= static_cast<int>(newObjData.textureCoords.size()))
				{
					validTextureCoordinates = false;
					break;
				}
			}
		}

		if (validTextureCoordinates)
			newFace.textureCoordIndices = {face.textureCoordIndices[0], face.textureCoordIndices[1], face.textureCoordIndices[2]};

		newFace.normalIndices = { v0, v1, v2 };

		newObjData.faces.push_back(newFace);
	}

	for (const auto& face : newObjData.faces)
	{
		glm::vec3 p0 = newObjData.vertices[face.vertexIndices[0]];
		glm::vec3 p1 = newObjData.vertices[face.vertexIndices[1]];
		glm::vec3 p2 = newObjData.vertices[face.vertexIndices[2]];

		glm::vec3 faceNormal = glm::cross(p1 - p0, p2 - p0);
		if (glm::dot(faceNormal, faceNormal) <= 1E-12f)
			continue;

		newObjData.normals[face.vertexIndices[0]] += faceNormal;
		newObjData.normals[face.vertexIndices[1]] += faceNormal;
		newObjData.normals[face.vertexIndices[2]] += faceNormal;
	}

	for (auto& n : newObjData.normals)
	{
		if (glm::length(n) > 0.0f)
			n = glm::normalize(n);
	}

	bool canCalculateTangents = !newObjData.vertices.empty() && !newObjData.faces.empty();
	for (const auto& face : newObjData.faces)
	{
		if (face.textureCoordIndices.size() < 3 || face.normalIndices.size() < 3)
		{
			canCalculateTangents = false;
			break;
		}
	}

	if (canCalculateTangents)
	{
		calculateTangents(newObjData);
	}

	return newObjData;
}