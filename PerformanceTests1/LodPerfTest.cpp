#include "pch.h"
#include "CppUnitTest.h"
#include "../3d-graphics-engine-opengl/lod.h"
using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace LodPerformanceTests
{
    TEST_CLASS(LodPerfTest)
    {
    public:
        TEST_METHOD(SimplifyAndConvertGrid)
        {
            constexpr int gridSize = 45;
            ObjData input;
            input.vertices.reserve((gridSize + 1) * (gridSize + 1));
            input.faces.reserve(gridSize * gridSize * 2);

            for (int y = 0; y <= gridSize; ++y)
            {
                for (int x = 0; x <= gridSize; ++x)
                    input.vertices.emplace_back(static_cast<float>(x), 0.0f, static_cast<float>(y));
            }

            auto index = [gridSize](int x, int y) { return y * (gridSize + 1) + x; };
            for (int y = 0; y < gridSize; ++y)
            {
                for (int x = 0; x < gridSize; ++x)
                {
                    ObjFace first;
                    first.vertexIndices = { index(x, y), index(x + 1, y), index(x, y + 1) };
                    input.faces.push_back(first);

                    ObjFace second;
                    second.vertexIndices = { index(x + 1, y), index(x + 1, y + 1), index(x, y + 1) };
                    input.faces.push_back(second);
                }
            }

            SimObject simObject = createSimObject(input);
            SimObject simplified = simplifyObject(std::move(simObject), 0.30f);
            ObjData output = convertSimObjectToObjData(simplified, input);
            Assert::IsFalse(output.faces.empty());
        }
    };
}